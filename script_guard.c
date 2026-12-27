/* AppRecipes.ScriptGuard.asi 1.0.1: prevents script crashes in GTA San Andreas 1.0 US.
 *
 * Scripts refer to peds, cars and objects by a handle. The game can delete one of them while a script waits. Most
 * commands of the game and of CLEO+ do not check for this, so they read through a null pointer and the game crashes.
 *
 * Before one of the commands in commands.h runs, we look up its handles. When one of them no longer exists, we skip the
 * command. A skipped condition is false. The same command on an existing ped, car or object is not changed.
 *
 * Other mods watch and change the functions with which the game reads parameters. Open San Andreas, for example, counts how many
 * were read, to change the angles and places in the shops that it moved. We therefore only look: we work out each handle from
 * the bytes of the script, call no function of the game for it, and write nothing.
 *
 * The first skip at each place in a script is in AppRecipes.ScriptGuard.log, next to the .asi. */

#include <windows.h>
#include "plugin_log.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HANDLER_TABLE 0x8A6168 /* the functions that run the commands, one for each hundred opcodes */
#define GROUPS 27
#define GLOBALS (*(uint8_t *const *)0x4640E0)        /* the address in an instruction of the game, because mods can move them */
#define MISSION_LOCALS (*(uint8_t *const *)0x46410B) /* the same */
#define SCRIPT_LOCALS 0x3C                           /* in a Script */
#define SCRIPT_IS_MISSION 0xDC
#define MAX_PLACES 512

typedef enum { PED, CAR, OBJECT } Kind;
typedef struct { uint8_t parameter, kind, minus_one; } Entity;
typedef struct { uint16_t opcode; uint8_t parameters, condition, entities; Entity entity[3]; const char *name; } Command;
typedef struct { uint8_t *items; const uint8_t *flags; int size; } Pool;
typedef struct { uint8_t links[8]; char name[8]; uint8_t *base, *ip; } Script;
typedef char(__thiscall *Handler)(Script *script, int opcode);
typedef int(__stdcall *PlusHandler)(Script *script);

#include "commands.h"
#define COMMAND_COUNT (sizeof COMMANDS / sizeof COMMANDS[0])

static const uintptr_t POOLS[] = {[PED] = 0xB74490, [CAR] = 0xB74494, [OBJECT] = 0xB7449C};
static const char *const KINDS[] = {[PED] = "ped", [CAR] = "car", [OBJECT] = "object"};

static const Command *g_command[0x1000];
static Handler g_original[GROUPS];
static PlusHandler g_plus[COMMAND_COUNT];
static uint8_t *g_code;
static size_t g_code_used;
static void(__stdcall *g_skip)(Script *script, int count);
static int(__stdcall *g_register)(int opcode, PlusHandler handler);
static struct { char name[8]; int offset, opcode; } g_places[MAX_PLACES];
static int g_place_count;
static char g_log_path[MAX_PATH];

static void log_text(const char *format, ...) {
    va_list args;
    va_start(args, format);
    plugin_log_v(g_log_path, format, args);
    va_end(args);
}

static int exists(Kind kind, int handle) {
    const Pool *pool = *(const Pool *const *)POOLS[kind];
    int index = handle >> 8;
    return pool && index >= 0 && index < pool->size && pool->flags[index] == (uint8_t)handle && !(handle & 0x80);
}

static void log_skip(const Script *script, const Command *command, Kind kind, int handle) {
    int offset = (int)(script->ip - script->base) - 2;
    for (int i = 0; i < g_place_count; i++)
        if (g_places[i].offset == offset && g_places[i].opcode == command->opcode && !memcmp(g_places[i].name, script->name, 8)) return;
    if (g_place_count == MAX_PLACES) return;
    memcpy(g_places[g_place_count].name, script->name, 8);
    g_places[g_place_count].offset = offset;
    g_places[g_place_count++].opcode = command->opcode;
    log_text("Script %.8s at %d: skipped %04X %s, the %s with handle %d does not exist.", script->name, offset, command->opcode,
             command->name, KINDS[kind], handle);
}

static void write_jump(uint8_t *at, const void *to) {
    int32_t distance = (int32_t)((uintptr_t)to - ((uintptr_t)at + 5));
    at[0] = 0xE9;
    memcpy(at + 1, &distance, 4);
}

/* The size of a parameter after its type, or -1 for a type that we do not know. */
static int parameter_size(const uint8_t *type) {
    switch (*type) {
    case 0x01: case 0x06: return 4;                                       /* a number of 32 bits, a real number */
    case 0x02: case 0x03: case 0x05: return 2;                            /* a global or local variable, a number of 16 bits */
    case 0x04: return 1;
    case 0x07: case 0x08: case 0x0C: case 0x0D: case 0x12: case 0x13: return 6; /* an item of a list */
    case 0x09: return 8;                                                  /* text */
    case 0x0A: case 0x0B: case 0x10: case 0x11: return 2;                 /* a variable with text */
    case 0x0E: return 1 + type[1];
    case 0x0F: return 16;
    default: return -1;
    }
}

static const int *local_variable(const Script *script, int index) {
    const uint8_t *locals = ((const uint8_t *)script)[SCRIPT_IS_MISSION] ? MISSION_LOCALS : (const uint8_t *)script + SCRIPT_LOCALS;
    return (const int *)locals + index;
}
static int read_16(const uint8_t *at) { uint16_t value; memcpy(&value, at, 2); return value; }

/* Work out a parameter as CollectParameters (0x464080) does. Return 0 when it is not a number. */
static int value_of(const Script *script, const uint8_t *type, int *value) {
    const uint8_t *data = type + 1;
    switch (*type) {
    case 0x01: case 0x06: memcpy(value, data, 4); return 1;
    case 0x02: memcpy(value, GLOBALS + read_16(data), 4); return 1;
    case 0x03: *value = *local_variable(script, read_16(data)); return 1;
    case 0x04: *value = *(const int8_t *)data; return 1;
    case 0x05: *value = (int16_t)read_16(data); return 1;
    case 0x07: case 0x08: {
        int index; /* the item, in a variable that is global when the last bit is set */
        if (data[5] & 0x80) memcpy(&index, GLOBALS + read_16(data + 2), 4);
        else index = *local_variable(script, read_16(data + 2));
        if (*type == 0x07) memcpy(value, GLOBALS + read_16(data) + 4 * index, 4);
        else *value = *local_variable(script, read_16(data) + index);
        return 1;
    }
    default: return 0;
    }
}

/* Skips the command and returns 1 when one of its entities no longer exists. */
static int skip_command(Script *script, const Command *command) {
    const uint8_t *type = script->ip;
    for (int i = 0, parameter = 0; i < command->entities; i++) {
        const Entity *entity = &command->entity[i];
        int handle, size;
        for (; parameter < entity->parameter; parameter++, type += 1 + size)
            if ((size = parameter_size(type)) < 0) return 0;
        if (!value_of(script, type, &handle)) return 0;
        if (exists(entity->kind, handle) || (handle == -1 && !entity->minus_one)) continue;
        log_skip(script, command, entity->kind, handle);
        g_skip(script, command->parameters);
        if (command->condition) ((void(__thiscall *)(Script *, int))0x4859D0)(script, 0); /* sets the condition result */
        return 1;
    }
    return 0;
}

static char __thiscall run_command(Script *script, int opcode) {
    const Command *command = opcode >= 0 && opcode < 0x1000 ? g_command[opcode] : NULL;
    if (command && skip_command(script, command)) return 0;
    return g_original[opcode / 100](script, opcode);
}

static int __stdcall run_plus_command(int index, Script *script) {
    if (skip_command(script, &COMMANDS[index])) return 0;
    return g_plus[index](script);
}

/* Returns the size of the whole instructions that cover the first 5 bytes, for the ways these functions start, or 0. */
static size_t start_size(const uint8_t *code) {
    static const struct { uint8_t size, length, bytes[6]; } STARTS[] = {
        {6, 6, {0x64, 0xA1, 0, 0, 0, 0}}, /* mov eax, fs:[0] */
        {8, 4, {0x6A, 0xFF, 0x64, 0xA1}}, /* push -1; mov eax, fs:[0] */
        {7, 3, {0x6A, 0xFF, 0x68}},       /* push -1; push imm32 */
        {7, 6, {0x8B, 0x44, 0x24, 0x04, 0x83, 0xEC}}, /* mov eax, [esp + 4]; sub esp, imm8 */
        {6, 2, {0x81, 0xEC}},             /* sub esp, imm32 */
    };
    for (size_t i = 0; i < sizeof STARTS / sizeof STARTS[0]; i++)
        if (!memcmp(code, STARTS[i].bytes, STARTS[i].length)) return STARTS[i].size;
    return 0;
}

static int hook_group(int group) {
    uint8_t *code = (uint8_t *)((const uintptr_t *)HANDLER_TABLE)[group];
    MEMORY_BASIC_INFORMATION memory;
    if (!VirtualQuery(code, &memory, sizeof memory) || memory.State != MEM_COMMIT) return 0;
    size_t size = start_size(code);
    DWORD old;
    if (!size || !VirtualProtect(code, size, PAGE_EXECUTE_READWRITE, &old)) return 0;
    uint8_t *copy = g_code + g_code_used;
    g_code_used += 16;
    memcpy(copy, code, size);
    write_jump(copy + size, code + size);
    g_original[group] = (Handler)(uintptr_t)copy;
    write_jump(code, (const void *)(uintptr_t)run_command);
    VirtualProtect(code, size, old, &old);
    FlushInstructionCache(GetCurrentProcess(), code, size);
    return 1;
}

/* CLEO+ registers its commands through this function. We register our own function for the commands in the table. */
static int __stdcall register_command(int opcode, PlusHandler handler) {
    const Command *command = (opcode & 0xFFFF) < 0x1000 ? g_command[opcode & 0xFFFF] : NULL;
    if (!command) return g_register(opcode, handler);
    int index = (int)(command - COMMANDS);
    g_plus[index] = handler;
    /* pop ecx; push index; push ecx; jmp run_plus_command */
    uint8_t *code = g_code + g_code_used;
    g_code_used += 16;
    code[0] = 0x59;
    code[1] = 0x68;
    memcpy(code + 2, &index, 4);
    code[6] = 0x51;
    write_jump(code + 7, (const void *)(uintptr_t)run_plus_command);
    static int logged;
    if (!logged++) log_text("CLEO+ is registering its commands, so they are covered too.");
    return g_register(opcode, (PlusHandler)(uintptr_t)code);
}

static int hook_register(HMODULE module) {
    uint8_t *base = (uint8_t *)module;
    const IMAGE_NT_HEADERS32 *nt = (const IMAGE_NT_HEADERS32 *)(base + ((const IMAGE_DOS_HEADER *)base)->e_lfanew);
    const IMAGE_IMPORT_DESCRIPTOR *import = (const IMAGE_IMPORT_DESCRIPTOR *)(base + nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress);
    for (; import->Name; import++)
        for (void **entry = (void **)(base + import->FirstThunk); *entry; entry++) {
            DWORD old;
            if (*entry != (void *)(uintptr_t)g_register || !VirtualProtect(entry, sizeof *entry, PAGE_READWRITE, &old)) continue;
            *entry = (void *)(uintptr_t)register_command;
            VirtualProtect(entry, sizeof *entry, old, &old);
            return 1;
        }
    return 0;
}

static void install(void) {
    HMODULE cleo = GetModuleHandleW(L"CLEO.asi"), plus = GetModuleHandleW(L"CLEO+.cleo");
    g_skip = cleo ? (void *)GetProcAddress(cleo, "_CLEO_SkipOpcodeParams@8") : NULL;
    g_register = cleo ? (void *)GetProcAddress(cleo, "_CLEO_RegisterOpcode@8") : NULL;
    g_code = VirtualAlloc(NULL, 16 * (GROUPS + COMMAND_COUNT), MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!g_skip || !g_register || !g_code) {
        log_text("1.0.1 off: CLEO was not found.");
        return;
    }
    /* mov edx, [eax + globals] and lea eax, [eax * 4 + mission locals] in CollectParameters */
    if (memcmp((const void *)0x4640DE, "\x8B\x90", 2) || memcmp((const void *)0x464108, "\x8D\x04\x85", 3)) {
        log_text("1.0.1 off: the game code is not what we expect.");
        return;
    }
    for (size_t i = 0; i < COMMAND_COUNT; i++) g_command[COMMANDS[i].opcode] = &COMMANDS[i];
    int hooked = 0;
    for (int group = 0; group < GROUPS; group++) {
        if (hook_group(group)) hooked++;
        else log_text("Commands %04X to %04X are not covered: their code is different.", group * 100, group * 100 + 99);
    }
    log_text("1.0.1 on: %d commands, %d of %d groups, CLEO+ %s.", (int)COMMAND_COUNT, hooked, GROUPS,
             plus && hook_register(plus) ? "found" : "not found");
}

#ifndef GUARD_TEST
BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID reserved) {
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        GetModuleFileNameA(module, g_log_path, sizeof g_log_path - 4);
        char *dot = strrchr(g_log_path, '.');
        strcpy(dot ? dot : g_log_path + strlen(g_log_path), ".log");
        install();
    }
    return TRUE;
}
#endif

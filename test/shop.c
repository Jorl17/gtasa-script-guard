/* The command that crashed in the clothes shop: SET_CHAR_HEADING, with a mod that counts the parameters as Open San Andreas does.
 * It runs with the real CollectParameters of the game, and compares every kind of parameter with it.
 *     shop.exe <gta_sa.exe> */
#define GUARD_TEST
#include "../script_guard.c"
#define SCRIPT_PARAMS 0xA43C78
#define READ_PARAMETERS 0x464080
typedef void(__thiscall *ReadParameters)(Script *script, int count);
static uint8_t g_space[0x900000]; /* the test is at the address of the game, and this is where its code and data go */
static int g_failed, g_count;
static ReadParameters g_real;
static float g_angle;
static int g_handle;
static void check(int ok, const char *what) { printf("%s  %s\n", ok ? "ok    " : "FAILED", what); g_failed += !ok; }
/* The shop is turned by 15 degrees, and the angle is parameter 1 of the command. */
static void __thiscall counting(Script *script, int count) {
    g_real(script, count);
    if (g_count <= 1 && 1 < g_count + count) ((float *)SCRIPT_PARAMS)[1 - g_count] = 165;
    g_count += count;
}
static char __thiscall set_heading(Script *script, int opcode) { /* what the game does */
    (void)opcode;
    ((ReadParameters)READ_PARAMETERS)(script, 2);
    g_handle = *(int *)SCRIPT_PARAMS;
    g_angle = ((float *)SCRIPT_PARAMS)[1];
    return 0;
}
static void __stdcall skip(Script *script, int count) { (void)count; script->ip += 8; }
static void run(Script *script, uint8_t *code) {
    script->base = code - 100; script->ip = code;
    g_count = 0; g_handle = 0; g_angle = 0;
    run_command(script, 0x173);
}
int main(int argc, char **argv) {
    static uint8_t header[0x1000], trampolines[64], script_memory[0x100], flags[64], globals[1];
    static uint8_t code[256]; /* $9BF4 and 180.0, as in the shop */
    static Pool peds = {globals, flags, 64};
    DWORD old;
    setvbuf(stdout, NULL, _IONBF, 0);
    uint8_t *first = g_space, *last = first + sizeof g_space;
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f || (uintptr_t)first > 0x463000 || !VirtualProtect(g_space, sizeof g_space, PAGE_EXECUTE_READWRITE, &old)) return 2;
    fread(header, 1, sizeof header, f);
    const IMAGE_NT_HEADERS32 *nt = (void *)(header + ((IMAGE_DOS_HEADER *)header)->e_lfanew);
    const IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++) {
        uint8_t *from = (uint8_t *)0x400000 + s[i].VirtualAddress, *to = from + s[i].SizeOfRawData, *start = from < first ? first : from;
        if (to > last) to = last;
        if (start >= to) continue;
        fseek(f, (long)(s[i].PointerToRawData + (uint32_t)(start - from)), SEEK_SET);
        fread(start, 1, (size_t)(to - start), f);
    }
    fclose(f);
    VirtualProtect(trampolines, sizeof trampolines, PAGE_EXECUTE_READWRITE, &old);
    strcpy(g_log_path, "shop.log");
    /* For local variables, the function jumps to 0x401F48, where the code of this test is. We put those instructions elsewhere. */
    static const uint8_t IS_MISSION[] = {0x8A, 0x91, 0xDC, 0, 0, 0}; /* mov dl, [ecx + 0xDC] */
    memcpy(trampolines + 32, IS_MISSION, sizeof IS_MISSION);
    write_jump(trampolines + 32 + sizeof IS_MISSION, (void *)0x464100);
    write_jump((uint8_t *)0x4640FB, trampolines + 32);
    static const uint8_t PARAMETERS[] = {0x02, 0xF4, 0x9B, 0x06, 0, 0, 0x34, 0x43};
    memcpy(code + 100, PARAMETERS, sizeof PARAMETERS);
    Script *script = (Script *)script_memory;
    memcpy(script->name, "cloth", 6);
    *(const Pool **)0xB74490 = &peds;
    flags[0x26] = 0x05;
    *(int *)(0xA49960 + 0x9BF4) = 0x2605;
    g_skip = skip;
    for (size_t i = 0; i < COMMAND_COUNT; i++) g_command[COMMANDS[i].opcode] = &COMMANDS[i];
    g_original[0x173 / 100] = set_heading;
    /* The other mod is installed first, as in the game. */
    memcpy(trampolines, (void *)READ_PARAMETERS, 5);
    write_jump(trampolines + 5, (void *)(READ_PARAMETERS + 5));
    g_real = (ReadParameters)(uintptr_t)trampolines;
    write_jump((uint8_t *)READ_PARAMETERS, (void *)(uintptr_t)counting);

    /* What 1.0.0 did: read the handle with the function of the game before the command. */
    script->ip = code + 100; g_count = 0;
    ((ReadParameters)READ_PARAMETERS)(script, 1);
    script->ip = code + 100;
    set_heading(script, 0x173);
    printf("        1.0.0: handle %08X, angle %g\n", g_handle, g_angle);
    check(g_handle == 0x43250000 && g_angle == 180, "1.0.0 gives the numbers of the crash: 165.0 as the handle");
    run(script, code + 100);
    printf("        now:   handle %08X, angle %g\n", g_handle, g_angle);
    check(g_handle == 0x2605 && g_angle == 165, "the shopkeeper is turned");
    flags[0x26] = 0x85;
    run(script, code + 100);
    check(g_handle == 0 && script->ip == code + 108, "a command for a person who no longer exists is still skipped");
    flags[0x26] = 0x05;

    /* Look at random parameters of every kind, and compare with the function of the game. */
    static uint8_t before[sizeof script_memory];
    int different = 0, changed = 0, tested = 0;
    for (int i = 0; i < 0x2000; i++) ((int *)0xA49960)[i] = i % 7 ? rand() * 40000 + rand() : i % 11;
    for (int i = 0; i < 200; i++) ((int *)0xA48960)[i] = i % 5 ? rand() * 40000 : i % 9;
    for (int round = 0; round < 200000; round++) {
        uint8_t *ip = code + 100;
        int type = 1 + rand() % 8, ours, *params = (int *)SCRIPT_PARAMS, mark = rand();
        for (int i = 0; i < 9; i++) ip[i] = (uint8_t)rand();
        ip[0] = (uint8_t)type;
        if (type == 2) ip[2] &= 0x3F;
        if (type == 3) { ip[1] &= 31; ip[2] = 0; }
        if (type == 7 || type == 8) {
            int global = rand() & 1;
            if (type == 7) ip[2] &= 0x1F; else { ip[1] &= 15; ip[2] = 0; }
            if (global) { int v = 28 * (rand() % 200); ip[3] = (uint8_t)v; ip[4] = (uint8_t)(v >> 8); ip[6] |= 0x80; }
            else { ip[3] = (uint8_t)(5 * (rand() % 6)); ip[4] = 0; ip[6] &= 0x7F; }
        }
        script_memory[SCRIPT_IS_MISSION] = rand() & 1;
        for (int i = 0; i < 32; i++) ((int *)(script_memory + SCRIPT_LOCALS))[i] = i % 5 ? rand() * 40000 : i % 9;
        script->ip = ip; params[0] = mark;
        memcpy(before, script_memory, sizeof before);
        int known = value_of(script, ip, &ours);
        changed += params[0] != mark || memcmp(before, script_memory, sizeof before);
        g_real(script, 1);
        tested++;
        different += !known || ours != params[0] || script->ip != ip + 1 + parameter_size(ip);
    }
    printf("        %d parameters, %d different, %d times we changed something\n", tested, different, changed);
    check(!different, "we read every kind of parameter as the game does");
    check(!changed, "looking changes nothing");
    printf("%d failed\n", g_failed);
    return g_failed;
}

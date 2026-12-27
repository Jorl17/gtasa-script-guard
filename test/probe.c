/* Runs script commands of the game, loaded from gta_sa.exe, on entities that are alive, missing or -1, and prints where
 * each one crashes. Usage: probe.exe <gta_sa.exe> <CLEO+.cleo> <NewOpcodes.cleo> <tests.txt> */
#ifdef GUARD
#include "script_guard.c"
#endif
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint8_t g_space[0x1400000];
#define DATA 0x8A4000
#define DATA_END 0xCA0000
static uint8_t *g_saved, g_ped[0x7C4 * 2], g_car[0xA18 * 2], g_object[0x19C * 2], g_flags[8], g_script[0x200], g_bytes[4096];
static struct { void *items; uint8_t *flags; int size, first; } g_pools[3];
static void *g_jump[5]; static void *g_seh; static volatile LONG g_running, g_serial; static uint32_t g_eip, g_at;
static HANDLE g_main; static DWORD g_main_id;
static void recover(void) { __builtin_longjmp(g_jump, 1); }
static LONG CALLBACK fault(EXCEPTION_POINTERS *e) {
    if (!g_running || GetCurrentThreadId() != g_main_id || e->ExceptionRecord->ExceptionCode < 0xC0000000) return EXCEPTION_CONTINUE_SEARCH;
    g_eip = e->ContextRecord->Eip; g_at = e->ExceptionRecord->NumberParameters > 1 ? (uint32_t)e->ExceptionRecord->ExceptionInformation[1] : 0xFFFFFFFF;
    g_running = 0; e->ContextRecord->Eip = (DWORD)(uintptr_t)recover; e->ContextRecord->Esp = (e->ContextRecord->Esp & ~15u) - 256;
    return EXCEPTION_CONTINUE_EXECUTION;
}
static DWORD WINAPI watch(void *u) { (void)u; LONG last = -1; for (;;) { Sleep(250); LONG s = g_serial; if (g_running && s == last) { SuspendThread(g_main); if (g_running && g_serial == s) { CONTEXT c; c.ContextFlags = CONTEXT_FULL; GetThreadContext(g_main, &c); g_running = 0; g_eip = c.Eip; g_at = 0xEEEEEEEE; c.Eip = (DWORD)(uintptr_t)recover; SetThreadContext(g_main, &c); } ResumeThread(g_main); } last = s; } }
static void jump_to(uintptr_t at, void *to) { *(uint8_t *)at = 0xE9; *(int32_t *)(at + 1) = (int32_t)((uintptr_t)to - (at + 5)); }
static uint8_t g_heap[1 << 20]; static size_t g_used;
static void *__cdecl take(size_t n) { n = (n + 31) & ~15u; if (g_used + n > sizeof g_heap) g_used = 0; void *p = g_heap + g_used; memset(p, 0, n); g_used += n; return p; }
static void __cdecl nothing(void) {}
static HMODULE WINAPI module_of(const char *name) { if (!name) return (HMODULE)0x400000; WCHAR w[MAX_PATH]; MultiByteToWideChar(CP_ACP, 0, name, -1, w, MAX_PATH); return GetModuleHandleW(w); }
static void silence(void) {
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    static const struct { const char *name; uint8_t bytes; } boxes[] = {{"MessageBoxA", 16}, {"MessageBoxW", 16}, {"MessageBoxExA", 20}, {"MessageBoxExW", 20}, {"MessageBoxIndirectA", 4}, {"MessageBoxIndirectW", 4}, {"MessageBoxTimeoutA", 24}, {"MessageBoxTimeoutW", 24}, {"DialogBoxParamA", 20}, {"DialogBoxParamW", 20}};
    HMODULE user = LoadLibraryA("user32.dll");
    for (unsigned i = 0; i < sizeof boxes / sizeof boxes[0]; i++) {
        uint8_t *at = (uint8_t *)GetProcAddress(user, boxes[i].name); DWORD old;
        if (!at || !VirtualProtect(at, 8, PAGE_EXECUTE_READWRITE, &old)) { fprintf(stderr, "could not silence %s\n", boxes[i].name); ExitProcess(4); }
        uint8_t code[8] = {0xB8, 1, 0, 0, 0, 0xC2, boxes[i].bytes, 0}; memcpy(at, code, 8);
    }
}
int main(int argc, char **argv) {
    if (argc < 5) return 2;
    char desk[64] = ""; GetUserObjectInformationA(GetThreadDesktop(GetCurrentThreadId()), UOI_NAME, desk, sizeof desk, NULL);
    if (strcmp(desk, "ScriptGuardTest")) return 5; /* only on the hidden desktop */
    silence();
    uintptr_t first = (uintptr_t)g_space, last = first + sizeof g_space; DWORD old;
    if (first > 0x401000 || last < DATA_END || !VirtualProtect(g_space, sizeof g_space, PAGE_EXECUTE_READWRITE, &old)) return 2;
    FILE *f = fopen(argv[1], "rb"); if (!f) return 2;
    IMAGE_DOS_HEADER dos; IMAGE_NT_HEADERS32 nt; IMAGE_SECTION_HEADER section[16];
    fread(&dos, sizeof dos, 1, f); fseek(f, dos.e_lfanew, SEEK_SET); fread(&nt, sizeof nt, 1, f); fread(section, sizeof section[0], nt.FileHeader.NumberOfSections, f);
    for (int i = 0; i < nt.FileHeader.NumberOfSections; i++) {
        uint8_t *data = malloc(section[i].SizeOfRawData + 1); fseek(f, (long)section[i].PointerToRawData, SEEK_SET); fread(data, 1, section[i].SizeOfRawData, f);
        for (uint32_t j = 0; j < section[i].SizeOfRawData; j++) { uintptr_t at = 0x400000 + section[i].VirtualAddress + j; if (at >= first && at < last) *(uint8_t *)at = data[j]; }
        free(data);
    }
    if (first <= 0x400000) { fseek(f, 0, SEEK_SET); fread((void *)0x400000, 1, 0x1000, f); }
    fclose(f);
    jump_to(0x61A5A0, take); jump_to(0x82119A, take); jump_to(0x72F420, take); jump_to(0x821195, take);
    jump_to(0x61A5B0, nothing); jump_to(0x82413F, nothing); jump_to(0x72F430, nothing); jump_to(0x8213AE, nothing);
    uint8_t *gm = (uint8_t *)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "GetModuleHandleA");
    if (VirtualProtect(gm, 8, PAGE_EXECUTE_READWRITE, &old)) jump_to((uintptr_t)gm, (void *)module_of);
    HMODULE cleo = LoadLibraryA("CLEO.asi"); void *(__cdecl *handler_of)(int) = cleo ? (void *)GetProcAddress(cleo, "handler_of") : NULL;
    if (!handler_of) { printf("no fake cleo %lu\n", GetLastError()); return 2; }
    for (int i = 2; i < 4; i++) { HMODULE m = LoadLibraryA(argv[i]); fprintf(stderr, "%s at %p error %lu\n", argv[i], (void *)m, m ? 0 : GetLastError()); }
    static uint32_t plus_at[0x8000];
    { FILE *t = fopen("../plus.txt", "r"); unsigned o, r; uint32_t base = (uint32_t)(uintptr_t)GetModuleHandleW(L"CLEO+.cleo"); while (base && t && fscanf(t, "%x %x", &o, &r) == 2) plus_at[o] = base + r; if (t) fclose(t); }
#ifdef GUARD
    strcpy(g_log_path, "guard.log"); install();
    for (int i = 0; i < 0x1000; i++) if (plus_at[i]) { register_command(i, (PlusHandler)(uintptr_t)plus_at[i]); plus_at[i] = (uint32_t)(uintptr_t)handler_of(i); }
#endif
    void *items[3] = {g_ped, g_car, g_object}; uint32_t pool_at[3] = {0xB74490, 0xB74494, 0xB7449C};
    for (int i = 0; i < 3; i++) { g_pools[i].items = items[i]; g_pools[i].flags = g_flags + 4; g_pools[i].size = 2; *(void **)(uintptr_t)pool_at[i] = &g_pools[i]; }
    g_flags[4] = 0x01; g_flags[5] = 0x81;
    g_saved = malloc(DATA_END - DATA); memcpy(g_saved, (void *)DATA, DATA_END - DATA);
    DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &g_main, 0, FALSE, DUPLICATE_SAME_ACCESS); g_main_id = GetCurrentThreadId();
    AddVectoredExceptionHandler(1, fault); CreateThread(NULL, 0, watch, NULL, 0, NULL);
    f = fopen(argv[4], "r"); static char line[4096], hex[4096], kind[16]; int op, ext, h;
    while (fgets(line, sizeof line, f)) {
        if (sscanf(line, "%x %d %15s %d %4095s", (unsigned *)&op, &ext, kind, &h, hex) != 5) continue;
        memset(g_bytes, 0, sizeof g_bytes); for (int i = 0; hex[2 * i]; i++) { unsigned v; sscanf(hex + 2 * i, "%2x", &v); g_bytes[i] = (uint8_t)v; }
        int size = (int)strlen(hex) / 2;
        memcpy((void *)DATA, g_saved, DATA_END - DATA); memset(g_ped, 0, sizeof g_ped); memset(g_car, 0, sizeof g_car); memset(g_object, 0, sizeof g_object); memset(g_script, 0, sizeof g_script);
        g_script[0xC5] = 1; memcpy(g_script + 8, "testing", 8); *(uint8_t **)(g_script + 0x10) = g_bytes; *(uint8_t **)(g_script + 0x14) = g_bytes + 2;
        int group = op / 100; void *plus = ext ? (void *)(uintptr_t)plus_at[op] : NULL;
        if (ext && !plus) { printf("%04X %s %d unregistered\n", op, kind, h); continue; }
        __asm__ volatile("movl %%fs:0, %0" : "=r"(g_seh));
        g_serial++; g_eip = 0; g_at = 0;
        if (!__builtin_setjmp(g_jump)) {
            g_running = 1;
            if (ext) ((int(__stdcall *)(void *))plus)(g_script); else ((char(__thiscall *)(void *, int))(*(uint32_t *)(0x8A6168 + 4 * group)))(g_script, op);
            g_running = 0; printf("%04X %s %d ok %d/%d %d\n", op, kind, h, (int)(*(uint8_t **)(g_script + 0x14) - g_bytes), size, g_script[0xC5]);
        } else printf("%04X %s %d fault %X %X\n", op, kind, h, g_eip, g_at);
        __asm__ volatile("movl %0, %%fs:0" : : "r"(g_seh)); __asm__ volatile("fninit"); fflush(stdout);
    }
    ExitProcess(0);
}

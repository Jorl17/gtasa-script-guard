#include <windows.h>
#include <stdint.h>
#include <string.h>
typedef uint8_t *T;
#define P ((int32_t *)0xA43C78)
static void *g_handlers[0x8000];
static void collect(T t, int n) { ((void(__thiscall *)(T, int))0x464080)(t, n); }
static void store(T t, int n) { ((void(__thiscall *)(T, int))0x464370)(t, n); }
__declspec(dllexport) void *__cdecl handler_of(int op) { return g_handlers[op & 0x7FFF]; }
float __stdcall GetFloat(T t) { collect(t, 1); float f; memcpy(&f, P, 4); return f; }
int __stdcall Zero(void) { return 0; }
int __stdcall Zero1(void *a) { (void)a; return 0; }
int __stdcall Zero2(void *a, void *b) { (void)a; (void)b; return 0; }
int __stdcall Zero3(void *a, void *b, void *c) { (void)a; (void)b; (void)c; return 0; }
int __stdcall GetInt(T t) { collect(t, 1); return P[0]; }
int __stdcall OperandType(T t) { return *(*(uint8_t **)(t + 0x14)); }
int __stdcall Version(void) { return 0x04040400; }
static char g_text[16];
char *__stdcall ReadString(T t, char *buf, int size) { uint8_t *ip = *(uint8_t **)(t + 0x14); char *o = buf ? buf : g_text; if (*ip == 9) { memcpy(g_text, ip + 1, 8); if (buf && size >= 9) memcpy(buf, g_text, 9); *(uint8_t **)(t + 0x14) = ip + 9; } else collect(t, 1); return o; }
int __stdcall Register(int op, void *f) { g_handlers[op & 0x7FFF] = f; return 1; }
void __stdcall Record(T t, int n) { store(t, n); }
void __stdcall Retrieve(T t, int n) { collect(t, n); }
void __stdcall SetFloat(T t, float f) { memcpy(P, &f, 4); store(t, 1); }
void __stdcall SetInt(T t, int v) { P[0] = v; store(t, 1); }
void __stdcall Cond(T t, int v) { ((void(__thiscall *)(T, int))0x4859D0)(t, v & 1); }
void __stdcall Skip(T t, int n) { while (n--) { if (**(uint8_t **)(t + 0x14) == 9) *(uint8_t **)(t + 0x14) += 9; else collect(t, 1); } }
void __stdcall WriteString(T t, char *s) { (void)s; collect(t, 1); }
void *__stdcall Pointer(T t) { return ((void *(__thiscall *)(T, int))0x464790)(t, 0); }
int32_t *missionLocals = (int32_t *)0xA48960; int32_t *opcodeParams = P; uint8_t *staticThreads = (uint8_t *)0xA8B430;

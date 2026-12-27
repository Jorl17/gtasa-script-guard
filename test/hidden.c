/* Runs a program on a desktop that is never shown, for at most 50 seconds, and reports the windows it opened there.
 * Usage: hidden.exe <output file> <command line> */
#include <windows.h>
#include <stdio.h>
static int g_windows;
static BOOL CALLBACK seen(HWND w, LPARAM p) { (void)p; char t[128] = "", c[64] = ""; if (!IsWindowVisible(w)) return TRUE; GetWindowTextA(w, t, 128); GetClassNameA(w, c, 64); printf("window on the hidden desktop: %s [%s]\n", t, c); g_windows++; return TRUE; }
int main(int argc, char **argv) {
    if (argc != 3) return 2;
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    HDESK desk = CreateDesktopA("ScriptGuardTest", NULL, NULL, 0, GENERIC_ALL, NULL); if (!desk) return 3;
    HANDLE job = CreateJobObjectA(NULL, NULL); JOBOBJECT_EXTENDED_LIMIT_INFORMATION l = {0};
    l.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE | JOB_OBJECT_LIMIT_DIE_ON_UNHANDLED_EXCEPTION; SetInformationJobObject(job, JobObjectExtendedLimitInformation, &l, sizeof l);
    SECURITY_ATTRIBUTES sa = {sizeof sa, NULL, TRUE}; HANDLE out = CreateFileA(argv[1], GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS, 0, NULL);
    STARTUPINFOA si = {sizeof si}; PROCESS_INFORMATION pi; si.lpDesktop = "ScriptGuardTest"; si.dwFlags = STARTF_USESTDHANDLES; si.hStdOutput = si.hStdError = out;
    if (!CreateProcessA(NULL, argv[2], NULL, NULL, TRUE, CREATE_SUSPENDED | CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) { printf("start error %lu\n", GetLastError()); return 4; }
    if (!AssignProcessToJobObject(job, pi.hProcess)) { TerminateProcess(pi.hProcess, 9); return 6; }
    ResumeThread(pi.hThread); DWORD w = WaitForSingleObject(pi.hProcess, 50000), code = 0;
    EnumDesktopWindows(desk, seen, 0); GetExitCodeProcess(pi.hProcess, &code);
    printf("%s, exit code %lu, visible windows %d\n", w ? "stopped after 50 s" : "finished", code, g_windows); TerminateJobObject(job, 9); return 0;
}

// winprobe.exe <seconds> <outfile>: every 100 ms, one line per visible top-level window of this desktop (title, class, rect, process id), only when the set changed
#include <windows.h>
#include <stdio.h>
#include <string.h>
static FILE* g_out; static char g_prev[16384]; static char g_cur[16384]; static DWORD g_t0;
static BOOL CALLBACK Enum(HWND h, LPARAM lp)
{
    (void)lp;
    if (!IsWindowVisible(h)) return TRUE;
    char title[160] = "", cls[80] = ""; RECT r; DWORD pid = 0;
    GetWindowTextA(h, title, sizeof(title)); GetClassNameA(h, cls, sizeof(cls)); GetWindowRect(h, &r); GetWindowThreadProcessId(h, &pid);
    if (strstr(cls, "Shell_") || strstr(cls, "Progman") || strstr(cls, "WorkerW") || !strcmp(cls, "Desktop")) return TRUE;
    char line[400]; snprintf(line, sizeof(line), "  [%s] \"%s\" %ldx%ld at %ld,%ld pid %lu\n", cls, title, r.right - r.left, r.bottom - r.top, r.left, r.top, (unsigned long)pid);
    strncat(g_cur, line, sizeof(g_cur) - strlen(g_cur) - 1);
    return TRUE;
}
int main(int argc, char** argv)
{
    int secs = argc > 1 ? atoi(argv[1]) : 60;
    g_out = fopen(argc > 2 ? argv[2] : "winprobe.txt", "w");
    g_t0 = GetTickCount();
    while ((int)(GetTickCount() - g_t0) < secs * 1000)
    {
        g_cur[0] = 0;
        EnumWindows(Enum, 0);
        if (strcmp(g_cur, g_prev))
        {
            fprintf(g_out, "t=%.1f s\n%s", (GetTickCount() - g_t0) / 1000.0, g_cur[0] ? g_cur : "  (no windows)\n");
            fflush(g_out);
            strcpy(g_prev, g_cur);
        }
        Sleep(100);
    }
    fclose(g_out);
    return 0;
}

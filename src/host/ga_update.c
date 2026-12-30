/* ga_update.c — see ga_update.h. Windows and Linux; Android gets inert stubs. */
#include "ga_update.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>

typedef struct Job { HANDLE proc; wchar_t status[MAX_PATH]; int started; GaUpdJob last; } Job;
static Job jobs[GA_UPD_N];
static const wchar_t *ACTION[GA_UPD_N] = { L"hd", L"pc6", L"release", L"check" };

static int exe_dir(wchar_t *dir, DWORD size)
{
    DWORD n = GetModuleFileNameW(NULL, dir, size);
    wchar_t *sep;
    if (!n || n >= size) return 0;
    sep = wcsrchr(dir, L'\\');
    if (!sep) return 0;
    *sep = 0;
    return 1;
}

static int script_path(wchar_t *script, DWORD size, wchar_t *dir)
{
    if (!exe_dir(dir, MAX_PATH)) return 0;
    if (_snwprintf(script, size, L"%ls\\downloads.ps1", dir) < 0) return 0;
    return GetFileAttributesW(script) != INVALID_FILE_ATTRIBUTES;
}

int ga_update_available(void)
{
    wchar_t dir[MAX_PATH], script[MAX_PATH + 32];
    return script_path(script, MAX_PATH + 32, dir);
}

int ga_update_busy(void)
{
    GaUpdJob j;
    for (int a = 0; a < GA_UPD_CHECK; a++) {
        ga_update_poll(a, &j);
        if (j.state == GA_UPD_RUN) return 1;
    }
    return 0;
}

int ga_update_start(int action)
{
    wchar_t dir[MAX_PATH], script[MAX_PATH + 32], tmp[MAX_PATH], cmd[4 * MAX_PATH];
    STARTUPINFOW si; PROCESS_INFORMATION pi;
    Job *j;
    if (action < 0 || action >= GA_UPD_N) return 0;
    j = &jobs[action];
    if (j->proc) {                                   /* still running? */
        if (WaitForSingleObject(j->proc, 0) == WAIT_TIMEOUT) return 0;
        CloseHandle(j->proc); j->proc = NULL;
    }
    if (action != GA_UPD_CHECK && ga_update_busy()) return 0;   /* one heavy job at a time */
    if (!script_path(script, MAX_PATH + 32, dir)) return 0;
    if (!GetTempPathW(MAX_PATH, tmp)) return 0;
    _snwprintf(j->status, MAX_PATH, L"%lsga_update_%lu_%ls.txt", tmp, GetCurrentProcessId(), ACTION[action]);
    DeleteFileW(j->status);
    _snwprintf(cmd, 4 * MAX_PATH,
               L"powershell.exe -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File \"%ls\" -Action %ls -Status \"%ls\"",
               script, ACTION[action], j->status);
    memset(&si, 0, sizeof si); si.cb = sizeof si;
    memset(&pi, 0, sizeof pi);
    if (!CreateProcessW(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, dir, &si, &pi)) return 0;
    CloseHandle(pi.hThread);
    j->proc = pi.hProcess;
    j->started = 1;
    memset(&j->last, 0, sizeof j->last);
    j->last.state = GA_UPD_RUN;
    return 1;
}

void ga_update_poll(int action, GaUpdJob *out)
{
    Job *j;
    FILE *f;
    memset(out, 0, sizeof *out);
    if (action < 0 || action >= GA_UPD_N) return;
    j = &jobs[action];
    if (!j->started) return;
    f = _wfopen(j->status, L"rb");
    if (f) {
        char line[600] = {0}, *p1, *p2;
        size_t n = fread(line, 1, sizeof line - 1, f);
        fclose(f);
        line[n] = 0;
        p1 = strchr(line, '|');
        p2 = p1 ? strchr(p1 + 1, '|') : NULL;
        if (p1 && p2) {
            *p1 = 0; *p2 = 0;
            j->last.state = !strcmp(line, "done") ? GA_UPD_DONE : !strcmp(line, "error") ? GA_UPD_ERROR : GA_UPD_RUN;
            j->last.pct = atoi(p1 + 1);
            snprintf(j->last.detail, sizeof j->last.detail, "%s", p2 + 1);
        }
    }
    /* helper gone without a final status: report an error */
    if (j->proc && WaitForSingleObject(j->proc, 0) == WAIT_OBJECT_0) {
        CloseHandle(j->proc); j->proc = NULL;
        if (j->last.state == GA_UPD_RUN) {
            j->last.state = GA_UPD_ERROR;
            snprintf(j->last.detail, sizeof j->last.detail, "%s", "helper stopped");
        }
    }
    *out = j->last;
}

/* "v0.5-test" -> 5000, "0.6" -> 6000, "1.2.3" -> 1002003 (major*1e6 + minor*1e3 + patch) */
static long version_num(const char *s)
{
    long v[3] = {0, 0, 0};
    int k = 0;
    while (*s && (*s < '0' || *s > '9')) s++;
    while (*s && k < 3) {
        if (*s >= '0' && *s <= '9') v[k] = v[k] * 10 + (*s - '0');
        else if (*s == '.') k++;
        else break;
        s++;
    }
    return v[0] * 1000000L + v[1] * 1000L + v[2];
}

int ga_update_newer(char *tag, int tag_size)
{
    GaUpdJob j;
    ga_update_poll(GA_UPD_CHECK, &j);
    if (j.state != GA_UPD_DONE || !j.detail[0]) return 0;
    if (tag && tag_size > 0) snprintf(tag, (size_t)tag_size, "%s", j.detail);
    return version_num(j.detail) > version_num(GA_APP_VERSION);
}

int ga_update_pack_installed(int which)
{
    if (which) return GetFileAttributesW(L"data/hd_bg_pc_realesrgan/complete.ok") != INVALID_FILE_ATTRIBUTES;
    /* pack-N.txt (.txt: the installers only accept png/txt/ref) ships inside texture pack N: an older pack counts as missing, so the game
     * offers the download again (pack 2 = Gilius lightning in HD). */
    return GetFileAttributesW(L"data/hd_bg_v8") != INVALID_FILE_ATTRIBUTES &&
           GetFileAttributesW(L"data/hdobj/pack-2.txt") != INVALID_FILE_ATTRIBUTES;
}

void ga_update_restart(void)
{
    wchar_t exe[MAX_PATH], *cmd = _wcsdup(GetCommandLineW());
    STARTUPINFOW si; PROCESS_INFORMATION pi;
    if (!cmd || !GetModuleFileNameW(NULL, exe, MAX_PATH)) { free(cmd); return; }
    memset(&si, 0, sizeof si); si.cb = sizeof si;
    if (CreateProcessW(exe, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    }
    free(cmd);
}

#elif defined(__linux__) && !defined(__ANDROID__)
#include <sys/wait.h>
#include <unistd.h>

/* The helper is downloads.py (python3), next to the executable or in ../share/goldenaxe.
 * Only the HD packs are offered: the releases have no Linux package, so there is no
 * version check. Packs go to data/ in the current folder, where the game reads them. */
typedef struct Job { pid_t pid; char status[256]; int started; GaUpdJob last; } Job;
static Job jobs[GA_UPD_N];
static const char *const ACTION[GA_UPD_N] = { "hd", "pc6", NULL, NULL };
static char **g_argv;
static char g_exe[4096];
static char g_cwd[4096];

void ga_update_init(char **argv)
{
    ssize_t n = readlink("/proc/self/exe", g_exe, sizeof g_exe - 1);
    g_exe[n > 0 ? n : 0] = 0;
    if (!getcwd(g_cwd, sizeof g_cwd)) g_cwd[0] = 0;
    g_argv = argv;
}

static int script_path(char *out, size_t size)
{
    static const char *const REL[] = { "downloads.py", "../share/goldenaxe/downloads.py" };
    const char *sep = strrchr(g_exe, '/');
    if (!sep) return 0;
    for (int i = 0; i < 2; i++) {
        int n = snprintf(out, size, "%.*s/%s", (int)(sep - g_exe), g_exe, REL[i]);
        if (n > 0 && (size_t)n < size && access(out, R_OK) == 0) return 1;
    }
    return 0;
}

int ga_update_available(void)
{
    char script[4200];
    return script_path(script, sizeof script);
}

int ga_update_busy(void)
{
    GaUpdJob j;
    for (int a = 0; a < GA_UPD_CHECK; a++) {
        ga_update_poll(a, &j);
        if (j.state == GA_UPD_RUN) return 1;
    }
    return 0;
}

int ga_update_start(int action)
{
    char script[4200];
    const char *tmp = getenv("XDG_RUNTIME_DIR");
    Job *j;
    if (action < 0 || action >= GA_UPD_N || !ACTION[action]) return 0;
    if (ga_update_busy()) return 0;                  /* one job at a time */
    if (!script_path(script, sizeof script)) return 0;
    j = &jobs[action];
    if (!tmp || !*tmp || access(tmp, W_OK) != 0) tmp = "/tmp";
    snprintf(j->status, sizeof j->status, "%.200s/ga_update_%ld_%s.txt", tmp, (long)getpid(), ACTION[action]);
    unlink(j->status);
    j->pid = fork();
    if (j->pid < 0) { j->pid = 0; return 0; }
    if (j->pid == 0) {
        execlp("python3", "python3", script, "--action", ACTION[action], "--status", j->status, (char *)NULL);
        _exit(127);
    }
    j->started = 1;
    memset(&j->last, 0, sizeof j->last);
    j->last.state = GA_UPD_RUN;
    return 1;
}

void ga_update_poll(int action, GaUpdJob *out)
{
    Job *j;
    FILE *f;
    int gone, st = 0;
    memset(out, 0, sizeof *out);
    if (action < 0 || action >= GA_UPD_N) return;
    j = &jobs[action];
    if (!j->started) return;
    /* check the process first: whatever it wrote before exiting is then read below */
    gone = j->pid > 0 && waitpid(j->pid, &st, WNOHANG) != 0;
    f = j->last.state == GA_UPD_RUN ? fopen(j->status, "rb") : NULL;
    if (f) {
        char line[600] = {0}, *p1, *p2;
        size_t n = fread(line, 1, sizeof line - 1, f);
        fclose(f);
        line[n] = 0;
        p1 = strchr(line, '|');
        p2 = p1 ? strchr(p1 + 1, '|') : NULL;
        if (p1 && p2) {
            *p1 = 0; *p2 = 0;
            j->last.state = !strcmp(line, "done") ? GA_UPD_DONE : !strcmp(line, "error") ? GA_UPD_ERROR : GA_UPD_RUN;
            j->last.pct = atoi(p1 + 1);
            snprintf(j->last.detail, sizeof j->last.detail, "%s", p2 + 1);
        }
    }
    if (gone) {
        int code = WIFEXITED(st) ? WEXITSTATUS(st) : -1;
        j->pid = 0;
        unlink(j->status);
        if (j->last.state == GA_UPD_RUN) {           /* no final status: report an error */
            j->last.state = GA_UPD_ERROR;
            snprintf(j->last.detail, sizeof j->last.detail, "%s", code == 127 ? "python3 not found" : "helper stopped");
        }
    }
    *out = j->last;
}

int ga_update_newer(char *tag, int tag_size) { (void)tag; (void)tag_size; return 0; }

int ga_update_pack_installed(int which)
{
    if (which) return access("data/hd_bg_pc_realesrgan/complete.ok", F_OK) == 0;
    return access("data/hd_bg_v8", F_OK) == 0 && access("data/hdobj/pack-2.txt", F_OK) == 0;
}

/* The window is still open here: the new copy is started as a child, like on Windows. */
void ga_update_restart(void)
{
    pid_t pid;
    if (!g_argv || !g_exe[0]) return;
    pid = fork();
    if (pid == 0) {
        /* arguments may hold paths relative to the folder the game was started from */
        if (g_cwd[0] && chdir(g_cwd) != 0) _exit(127);
        execv(g_exe, g_argv);
        _exit(127);
    }
}

#else  /* Android has its own launcher for downloads */

int  ga_update_available(void) { return 0; }
int  ga_update_start(int action) { (void)action; return 0; }
void ga_update_poll(int action, GaUpdJob *out) { (void)action; memset(out, 0, sizeof *out); }
int  ga_update_busy(void) { return 0; }
int  ga_update_newer(char *tag, int tag_size) { (void)tag; (void)tag_size; return 0; }
int  ga_update_pack_installed(int which) { (void)which; return 1; }
void ga_update_restart(void) {}

#endif

/*
 * platform.c - Diferencias entre Linux y Windows (carpetas, ficheros, hilos).
 */
#ifdef __APPLE__
#include <stdint.h>
#include <mach-o/dyld.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "platform.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <direct.h>
#include <sys/stat.h>
#else
#include <dirent.h>
#include <pthread.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

const char *plat_exe_dir(void) {
    static char dir[512];
    static int done;
    if (done) return dir;
    done = 1;
#ifdef _WIN32
    DWORD n = GetModuleFileNameA(NULL, dir, sizeof dir - 1);
    if (n == 0 || n >= sizeof dir - 1) { dir[0] = 0; return dir; }
    dir[n] = 0;
#elif defined(__APPLE__)
    uint32_t n = sizeof dir;            /* macOS no tiene /proc */
    if (_NSGetExecutablePath(dir, &n) != 0) { dir[0] = 0; return dir; }
#else
    ssize_t n = readlink("/proc/self/exe", dir, sizeof dir - 1);
    if (n <= 0) { dir[0] = 0; return dir; }
    dir[n] = 0;
#endif
    char *s = strrchr(dir, PLAT_SEP);
    if (s) *s = 0; else dir[0] = 0;
    return dir;
}

const char *plat_launcher_data(void) {
    const char *d = getenv("RECOMPLAUNCHER_DATA");
    return d && *d ? d : NULL;
}

/* Modo portable: con un fichero portable.txt junto al ejecutable, la
   configuración y todo lo del usuario van a esa misma carpeta */
int plat_portable(void) {
    static int done, on;
    if (done) return on;
    done = 1;
    const char *e = plat_exe_dir();
    if (!e[0]) return 0;
    char p[600];
    snprintf(p, sizeof p, "%s%cportable.txt", e, PLAT_SEP);
    FILE *f = fopen(p, "rb");
    if (f) { fclose(f); on = 1; }
    return on;
}

const char *plat_config_dir(void) {
    static char dir[512];
    if (dir[0]) return dir;
    if (plat_launcher_data()) { snprintf(dir, sizeof dir, "%s", plat_launcher_data()); return dir; }
    if (plat_portable()) { snprintf(dir, sizeof dir, "%s", plat_exe_dir()); return dir; }
#ifdef _WIN32
    const char *app = getenv("APPDATA");
    snprintf(dir, sizeof dir, "%s\\gng-recomp", app && *app ? app : ".");
#else
    const char *xdg = getenv("XDG_CONFIG_HOME");
    const char *home = getenv("HOME");
    if (xdg && *xdg) snprintf(dir, sizeof dir, "%s/gng-recomp", xdg);
    else snprintf(dir, sizeof dir, "%s/.config/gng-recomp", home && *home ? home : ".");
#endif
    return dir;
}

const char *plat_user_data_dir(void) {
    static char dir[512];
    if (dir[0]) return dir;
    if (plat_launcher_data()) { snprintf(dir, sizeof dir, "%s", plat_launcher_data()); return dir; }
#ifdef _WIN32
    const char *app = getenv("LOCALAPPDATA");
    snprintf(dir, sizeof dir, "%s\\gng-recomp", app && *app ? app : ".");
#else
    const char *xdg = getenv("XDG_DATA_HOME");
    const char *home = getenv("HOME");
    if (xdg && *xdg) snprintf(dir, sizeof dir, "%s/gng-recomp", xdg);
    else snprintf(dir, sizeof dir, "%s/.local/share/gng-recomp", home && *home ? home : ".");
#endif
    return dir;
}

static int mk1(const char *d) {
#ifdef _WIN32
    return _mkdir(d);
#else
    return mkdir(d, 0755);
#endif
}

void plat_mkdir(const char *dir) {
    char p[700];
    snprintf(p, sizeof p, "%s", dir);
    for (char *s = p + 1; *s; s++) {
        if (*s != '/' && *s != PLAT_SEP) continue;
        char sep = *s;
        *s = 0;
        if (!plat_is_dir(p)) mk1(p);
        *s = sep;
    }
    mk1(p);
}

int plat_file_exists(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

int plat_is_dir(const char *path) {
    struct stat st;
    return stat(path, &st) == 0 && (st.st_mode & S_IFMT) == S_IFDIR;
}

int plat_rename(const char *from, const char *to) {
#ifdef _WIN32
    return MoveFileExA(from, to, MOVEFILE_REPLACE_EXISTING) ? 0 : -1;
#else
    return rename(from, to);
#endif
}

void plat_list_dir(const char *dir, void (*fn)(const char *name, void *ctx), void *ctx) {
#ifdef _WIN32
    char pat[600];
    snprintf(pat, sizeof pat, "%s\\*", dir);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (strcmp(fd.cFileName, ".") && strcmp(fd.cFileName, "..")) fn(fd.cFileName, ctx);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
#else
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d)))
        if (strcmp(e->d_name, ".") && strcmp(e->d_name, "..")) fn(e->d_name, ctx);
    closedir(d);
#endif
}

const char *plat_language(void) {
#ifdef _WIN32
    static char l[9];
    if (GetLocaleInfoA(LOCALE_USER_DEFAULT, LOCALE_SISO639LANGNAME, l, sizeof l)) return l;
#endif
    return "";
}

int plat_cpu_count(void) {
#ifdef _WIN32
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    return si.dwNumberOfProcessors > 0 ? (int)si.dwNumberOfProcessors : 1;
#else
    long n = sysconf(_SC_NPROCESSORS_ONLN);
    return n > 0 ? (int)n : 1;
#endif
}

/* ---- hilos ---- */

struct plat_thread {
    void (*fn)(void *);
    void *arg;
#ifdef _WIN32
    HANDLE h;
#else
    pthread_t t;
#endif
};

#ifdef _WIN32
static DWORD WINAPI thread_main(LPVOID p) {
    plat_thread *t = p;
    t->fn(t->arg);
    return 0;
}
#else
static void *thread_main(void *p) {
    plat_thread *t = p;
    t->fn(t->arg);
    return NULL;
}
#endif

plat_thread *plat_thread_start(void (*fn)(void *), void *arg) {
    plat_thread *t = malloc(sizeof *t);
    if (!t) return NULL;
    t->fn = fn;
    t->arg = arg;
#ifdef _WIN32
    t->h = CreateThread(NULL, 0, thread_main, t, 0, NULL);
    if (!t->h) { free(t); return NULL; }
#else
    if (pthread_create(&t->t, NULL, thread_main, t)) { free(t); return NULL; }
#endif
    return t;
}

void plat_thread_join(plat_thread *t) {
    if (!t) return;
#ifdef _WIN32
    WaitForSingleObject(t->h, INFINITE);
    CloseHandle(t->h);
#else
    pthread_join(t->t, NULL);
#endif
    free(t);
}

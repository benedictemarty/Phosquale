/* SPDX-License-Identifier: EUPL-1.2 */
#include "systeme.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#include <io.h>
#include <windows.h>

void system_path(char *path) { for (; *path; path++) if (*path == '\\') *path = '/'; }

void system_start(int argc, char **argv)
{
    SetConsoleOutputCP(CP_UTF8);
    SetErrorMode(SEM_FAILCRITICALERRORS);                 /* lecteur sans disque : une erreur, pas une fenêtre */
    /* --type-keys garde ses \n ; toutes les autres valeurs sont des chemins, des nombres ou une adresse */
    for (int i = 1; i < argc; i++) if (strcmp(argv[i - 1], "--type-keys") && strncmp(argv[i], "--type-keys=", 12)) system_path(argv[i]);
}

static bool system_exe(char *path, size_t cap) { DWORD k = GetModuleFileNameA(NULL, path, (DWORD)cap); system_path(path); return k && k < cap; }

bool system_replace(const char *from, const char *to) { return MoveFileExA(from, to, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH); }
void system_folder(const char *path) { _mkdir(path); }
unsigned system_drives(void) { return GetLogicalDrives(); }
bool system_here(char *path, size_t cap) { if (!_getcwd(path, (int)cap)) return false; system_path(path); return true; }

bool system_same(const char *a, const char *b)         /* st_ino vaut toujours 0 sous Windows */
{
    BY_HANDLE_FILE_INFORMATION x[2];
    const char *p[2] = {a, b};
    for (int i = 0; i < 2; i++) {
        HANDLE h = CreateFileA(p[i], 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
        if (h == INVALID_HANDLE_VALUE) return false;
        bool ok = GetFileInformationByHandle(h, &x[i]);
        CloseHandle(h);
        if (!ok) return false;
    }
    return x[0].dwVolumeSerialNumber == x[1].dwVolumeSerialNumber && x[0].nFileIndexHigh == x[1].nFileIndexHigh && x[0].nFileIndexLow == x[1].nFileIndexLow;
}
#else
#include <unistd.h>

void system_path(char *path) { (void)path; }
void system_start(int argc, char **argv) { (void)argc; (void)argv; }
static bool system_exe(char *path, size_t cap)
{
    ssize_t k = readlink("/proc/self/exe", path, cap);
    if (k <= 0 || (size_t)k >= cap) return false;
    path[k] = 0;
    return true;
}

bool system_replace(const char *from, const char *to) { return !rename(from, to); }
void system_folder(const char *path) { mkdir(path, 0777); }
unsigned system_drives(void) { return 0; }
bool system_here(char *path, size_t cap) { return getcwd(path, cap) != NULL; }

bool system_same(const char *a, const char *b)
{
    struct stat x, y;
    return !stat(a, &x) && !stat(b, &y) && x.st_dev == y.st_dev && x.st_ino == y.st_ino;
}
#endif

bool system_beside(char *path, size_t cap, const char *name)
{
    char *slash = system_exe(path, cap) ? strrchr(path, '/') : NULL;
    if (!slash || (size_t)(slash - path) + strlen(name) + 2 > cap) return false;
    strcpy(slash + 1, name);
    return true;
}

#pragma once
#include <stdio.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <direct.h>
#include <windows.h>
static inline int wide_path(const char *src, wchar_t *out) {
    return MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, src, -1, out, 4096);
}
static inline FILE *profile_file(const char *name, int write) {
    wchar_t path[4096];
    return wide_path(name, path) ? _wfopen(path, write ? L"wb" : L"rb") : NULL;
}
static inline int replace_file(const char *from, const char *to) {
    wchar_t a[4096], b[4096];
    return wide_path(from, a) && wide_path(to, b) &&
                   MoveFileExW(a, b, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)
               ? 0
               : -1;
}
static inline int test_folder(char *dst, size_t len) {
    for (int i = 0; i < 30; i++) {
        snprintf(dst, len, "pilot-test-%lu-%d", (unsigned long)GetCurrentProcessId(), i);
        if (!_mkdir(dst))
            return 1;
    }
    return 0;
}
#define remove_dir _rmdir
#else
#include <stdlib.h>
#include <unistd.h>
static inline FILE *profile_file(const char *name, int write) { return fopen(name, write ? "wb" : "rb"); }
#define replace_file rename
#define remove_dir rmdir
static inline int test_folder(char *dst, size_t len) {
    snprintf(dst, len, "/tmp/starfall-XXXXXX");
    return mkdtemp(dst) != NULL;
}
#endif

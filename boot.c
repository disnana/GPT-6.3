#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#ifdef _WIN32
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

static FILE *logfile;

void boot_log(int level, const char *fmt, va_list args) {
  FILE *out = logfile ? logfile : stderr;
  fprintf(out, "[%d] ", level);
  vfprintf(out, fmt, args);
  fputc('\n', out);
  fflush(out);
}

void boot_begin(void) {
#ifdef _WIN32
  static wchar_t path[32768];
  DWORD n = GetModuleFileNameW(NULL, path, 32768);
  if (n > 0 && n < 32768) {
    wchar_t *end = wcsrchr(path, L'\\');
    if (end) {
      *end = 0;
      SetCurrentDirectoryW(path);
    }
  }
#endif
  logfile = fopen("godbreak.log", "w");
#ifdef _WIN32
  // Only affect modules loaded by this game after startup. Keep graphics
  // drivers and local runtime dependencies available.
  DWORD locations =
      LOAD_LIBRARY_SEARCH_APPLICATION_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32;
  if (!SetDefaultDllDirectories(locations) && logfile)
    fprintf(logfile, "Restricted library search unavailable (%lu)\n",
            GetLastError());
  PROCESS_MITIGATION_IMAGE_LOAD_POLICY images = {0};
  images.NoRemoteImages = 1;
  images.NoLowMandatoryLabelImages = 1;
  if (!SetProcessMitigationPolicy(ProcessImageLoadPolicy, &images,
                                  sizeof images) &&
      logfile)
    fprintf(logfile, "Image policy unavailable (%lu)\n", GetLastError());
  PROCESS_MITIGATION_EXTENSION_POINT_DISABLE_POLICY extensions = {0};
  extensions.DisableExtensionPoints = 1;
  if (!SetProcessMitigationPolicy(ProcessExtensionPointDisablePolicy, &extensions,
                                  sizeof extensions) && logfile)
    fprintf(logfile, "Extension policy unavailable (%lu)\n", GetLastError());
#endif
}

int boot_failure(const char *msg) {
  if (logfile) {
    fprintf(logfile, "Startup failed: %s\n", msg);
    fflush(logfile);
  }
#ifdef _WIN32
  wchar_t text[512];
  MultiByteToWideChar(CP_UTF8, 0, msg, -1, text, 512);
  MessageBoxW(NULL, text, L"GODBREAK", MB_OK | MB_ICONERROR);
#else
  fprintf(stderr, "%s\n", msg);
#endif
  return 1;
}

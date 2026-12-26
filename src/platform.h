/*
 * platform.h — Unified cross-platform abstraction for Uranium CLI.
 * Supports Unix, Linux, macOS, Android (Termux/NDK), iOS, and Windows.
 */

#ifndef URANIUM_PLATFORM_H
#define URANIUM_PLATFORM_H

#include "config.h"

#if defined(_WIN32) || defined(_WIN64)
  #include <windows.h>
  #include <io.h>
  #define URANIUM_OS_NAME "Windows"
  #define URANIUM_BUILD_SYSTEM "config.h (MSVC / MinGW)"
  static inline int uranium_is_tty(void) { return _isatty(_fileno(stdout)); }
#elif defined(__APPLE__)
  #include <TargetConditionals.h>
  #include <unistd.h>
  #include <sys/ioctl.h>
  #if TARGET_OS_IPHONE || defined(URANIUM_PLATFORM_IOS)
    #define URANIUM_OS_NAME "iOS"
  #else
    #define URANIUM_OS_NAME "macOS"
  #endif
  #define URANIUM_BUILD_SYSTEM "configure -> Makefile"
  static inline int uranium_is_tty(void) { return isatty(STDOUT_FILENO); }
#elif defined(__ANDROID__) || defined(URANIUM_PLATFORM_ANDROID)
  #include <unistd.h>
  #include <sys/ioctl.h>
  #define URANIUM_OS_NAME "Android"
  #define URANIUM_BUILD_SYSTEM "configure -> Makefile"
  static inline int uranium_is_tty(void) { return isatty(STDOUT_FILENO); }
#elif defined(__linux__) || defined(URANIUM_PLATFORM_LINUX)
  #include <unistd.h>
  #include <sys/ioctl.h>
  #define URANIUM_OS_NAME "Linux"
  #define URANIUM_BUILD_SYSTEM "configure -> Makefile"
  static inline int uranium_is_tty(void) { return isatty(STDOUT_FILENO); }
#else
  #include <unistd.h>
  #include <sys/ioctl.h>
  #define URANIUM_OS_NAME "Unix"
  #define URANIUM_BUILD_SYSTEM "configure -> Makefile"
  static inline int uranium_is_tty(void) { return isatty(STDOUT_FILENO); }
#endif

static inline int uranium_term_width(void) {
#if defined(_WIN32) || defined(_WIN64)
  CONSOLE_SCREEN_BUFFER_INFO csbi;
  if (GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &csbi)) {
    int w = csbi.srWindow.Right - csbi.srWindow.Left + 1;
    if (w >= 40 && w <= 240) return w;
  }
  return 80;
#else
  struct winsize ws;
  if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col >= 40) {
    return ws.ws_col > 200 ? 200 : ws.ws_col;
  }
  return 80;
#endif
}

static inline void uranium_enable_vt(void) {
#if defined(_WIN32) || defined(_WIN64)
  HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
  DWORD mode = 0;
  if (hOut != INVALID_HANDLE_VALUE && GetConsoleMode(hOut, &mode)) {
    SetConsoleMode(hOut, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
  }
  SetConsoleOutputCP(CP_UTF8);
  SetConsoleCP(CP_UTF8);
#endif
}

#endif /* URANIUM_PLATFORM_H */

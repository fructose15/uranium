/*
 * config.h — Windows configuration and command registry for Uranium CLI.
 *
 * Used when compiling Uranium on Windows with MSVC (cl / nmake), clang-cl,
 * or MinGW-w64 without running the POSIX ./configure script.
 *
 * Build with MSVC:
 *   nmake -f Makefile.win
 *
 * Build with MinGW-w64:
 *   gcc -std=c99 -I. -Isrc src/main.c src/locale.c src/html.c src/net.c ^
 *       -o uranium.exe -lwinhttp -lws2_32 -lm
 */

#ifndef URANIUM_CONFIG_H
#define URANIUM_CONFIG_H

#define URANIUM_NAME            "Uranium"
#define URANIUM_VERSION         "dev"
#define URANIUM_DEFAULT_HOME    "uranium://home"
#define URANIUM_USER_AGENT      "Uranium (Terminal Browser)"
#define URANIUM_MAX_URL         2048
#define URANIUM_MAX_LINKS       256
#define URANIUM_MAX_HISTORY     64
#define URANIUM_MAX_BOOKMARKS   64
#define URANIUM_MAX_BODY        (2 * 1024 * 1024)

#if defined(_WIN32) || defined(_WIN64)
  #ifndef URANIUM_PLATFORM_WINDOWS
    #define URANIUM_PLATFORM_WINDOWS 1
  #endif

  /* Enable native WinHTTP (TLS 1.2/1.3 included) and VT100 ANSI escapes */
  #ifndef URANIUM_USE_WINHTTP
    #define URANIUM_USE_WINHTTP 1
  #endif
  #ifndef URANIUM_USE_TLS
    #define URANIUM_USE_TLS 1
  #endif
  #ifndef URANIUM_USE_VT100
    #define URANIUM_USE_VT100 1
  #endif
  #ifndef URANIUM_DETECT_WIN_LOCALE
    #define URANIUM_DETECT_WIN_LOCALE 1
  #endif
  /* Embedded native window host (never launches external browser) */
  #ifndef URANIUM_USE_WEBVIEW_WIN32
    #define URANIUM_USE_WEBVIEW_WIN32 1
  #endif
  #ifndef URANIUM_WINDOW_WIDTH
    #define URANIUM_WINDOW_WIDTH 960
  #endif
  #ifndef URANIUM_WINDOW_HEIGHT
    #define URANIUM_WINDOW_HEIGHT 640
  #endif

  /* Default install directory on Windows */
  #ifndef URANIUM_INSTALL_PREFIX
    #define URANIUM_INSTALL_PREFIX "C:\\Program Files\\Uranium"
  #endif

  /* Auto-link required system libraries on MSVC */
  #if defined(_MSC_VER)
    #pragma comment(lib, "winhttp.lib")
    #pragma comment(lib, "ws2_32.lib")
    #pragma comment(lib, "user32.lib")
    #ifndef _CRT_SECURE_NO_WARNINGS
      #define _CRT_SECURE_NO_WARNINGS 1
    #endif
    #define URANIUM_STRCASECMP  _stricmp
    #define URANIUM_STRNCASECMP _strnicmp
    #define URANIUM_SNPRINTF    _snprintf
  #else
    #define URANIUM_STRCASECMP  strcasecmp
    #define URANIUM_STRNCASECMP strncasecmp
    #define URANIUM_SNPRINTF    snprintf
  #endif

  /* Suppress min/max macro collisions with C headers */
  #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
  #endif
  #ifndef NOMINMAX
    #define NOMINMAX
  #endif
#endif /* _WIN32 || _WIN64 */

/* -------------------------------------------------------------------------
 * Uranium Command Registry (shared across CLI dispatch and Windows shell)
 * Generates command names, aliases, and shortcut metadata from one table.
 * ------------------------------------------------------------------------- */
typedef enum {
  URANIUM_CMD_NONE = 0,
  URANIUM_CMD_OPEN,
  URANIUM_CMD_BACK,
  URANIUM_CMD_FORWARD,
  URANIUM_CMD_RELOAD,
  URANIUM_CMD_LINKS,
  URANIUM_CMD_FOLLOW,
  URANIUM_CMD_FIND,
  URANIUM_CMD_BOOKMARK,
  URANIUM_CMD_BOOKMARKS,
  URANIUM_CMD_HISTORY,
  URANIUM_CMD_LANG,
  URANIUM_CMD_CONFIG,
  URANIUM_CMD_WINDOW,
  URANIUM_CMD_LOGO,
  URANIUM_CMD_CLEAR,
  URANIUM_CMD_HELP,
  URANIUM_CMD_QUIT
} UraniumCommandId;

#define URANIUM_COMMAND_TABLE(X) \
  X(URANIUM_CMD_OPEN,      "open",      "go",    "o",  "<url>")      \
  X(URANIUM_CMD_WINDOW,    "window",    "win",   "w",  "[url]")      \
  X(URANIUM_CMD_BACK,      "back",      "prev",  "b",  "")           \
  X(URANIUM_CMD_FORWARD,   "forward",   "next",  "f",  "")           \
  X(URANIUM_CMD_RELOAD,    "reload",    "refresh","r", "")           \
  X(URANIUM_CMD_LINKS,     "links",     "ls",    "l",  "")           \
  X(URANIUM_CMD_FOLLOW,    "follow",    "click", "",   "<n>")        \
  X(URANIUM_CMD_FIND,      "find",      "/",     "",   "<text>")     \
  X(URANIUM_CMD_BOOKMARK,  "bookmark",  "bm",    "",   "")           \
  X(URANIUM_CMD_BOOKMARKS, "bookmarks", "bms",   "",   "")           \
  X(URANIUM_CMD_HISTORY,   "history",   "hist",  "h",  "")           \
  X(URANIUM_CMD_LANG,      "lang",      "locale","",   "[code|auto]")\
  X(URANIUM_CMD_CONFIG,    "config",    "info",  "",   "")           \
  X(URANIUM_CMD_LOGO,      "logo",      "",      "",   "")           \
  X(URANIUM_CMD_CLEAR,     "clear",     "cls",   "c",  "")           \
  X(URANIUM_CMD_HELP,      "help",      "?",     "",   "")           \
  X(URANIUM_CMD_QUIT,      "quit",      "exit",  "q",  "")

/* Windows shell helper commands mapped into config.h */
#define URANIUM_WIN_CMD_BUILD_MSVC   "cl /nologo /O2 /I. /Isrc src\\main.c src\\locale.c src\\html.c src\\net.c src\\window.c /Fe:uranium.exe winhttp.lib ws2_32.lib user32.lib gdi32.lib"
#define URANIUM_WIN_CMD_BUILD_MINGW  "gcc -std=c99 -O2 -I. -Isrc src/main.c src/locale.c src/html.c src/net.c src/window.c -o uranium.exe -lwinhttp -lws2_32 -luser32 -lgdi32 -lm"
#define URANIUM_WIN_CMD_WINDOW       "uranium.exe --window uranium://home"
#define URANIUM_WIN_CMD_INSTALL      "if not exist \"%LOCALAPPDATA%\\Uranium\" mkdir \"%LOCALAPPDATA%\\Uranium\" && copy /Y uranium.exe \"%LOCALAPPDATA%\\Uranium\\uranium.exe\""
#define URANIUM_WIN_CMD_RUN          "uranium.exe uranium://home"

#endif /* URANIUM_CONFIG_H */

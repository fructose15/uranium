/*
 * main.c — Uranium CLI Terminal Browser
 * Runs a lightweight interactive web browser directly in the terminal,
 * and can open Uranium's own embedded native web window (WKWebView / WebKitGTK / Win32)
 * without launching an external browser.
 * Uses the host machine's system language automatically.
 *
 * POSIX (Linux / macOS / Unix / Android / iOS): ./configure && make
 * Windows: nmake -f Makefile.win   OR   build.bat   (reads config.h)
 */

#include "config.h"
#include "html.h"
#include "locale.h"
#include "logo.h"
#include "net.h"
#include "platform.h"
#include "window.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  char history[URANIUM_MAX_HISTORY][URANIUM_MAX_URL];
  int hist_len;
  int hist_idx;
  char bookmarks[URANIUM_MAX_BOOKMARKS][URANIUM_MAX_URL];
  int bm_count;
  char current_url[URANIUM_MAX_URL];
  UraniumPage page;
  int use_color;
  int width;
} UraniumState;

static int has_native_webview(void) {
#if defined(URANIUM_USE_WKWEBVIEW) || defined(URANIUM_USE_WEBKITGTK) || \
    defined(URANIUM_USE_WEBVIEW_WIN32) || defined(_WIN32) || defined(_WIN64)
  return 1;
#else
  return 0;
#endif
}

static int normalize_url(const char *url, char *out, size_t out_sz) {
  if (!url || !url[0]) return -1;
  if (strncmp(url, "http://", 7) == 0 || strncmp(url, "https://", 8) == 0 || strncmp(url, "uranium://", 10) == 0) {
    snprintf(out, out_sz, "%s", url);
    return 0;
  }
  if (strchr(url, '.') != NULL && strchr(url, ' ') == NULL) {
    snprintf(out, out_sz, "https://%s", url);
    return 0;
  }
  return -1;
}

const char *uranium_builtin_page_html(const char *url) {
  if (strcmp(url, "uranium://home") == 0) {
    return "<html><head><title>Uranium Home</title></head><body>"
           "<h1>Uranium Terminal Browser</h1>"
           "<p>Browse websites directly inside your terminal without launching an external browser.</p>"
           "<ul>"
           "<li><a href=\"uranium://docs\">CLI Documentation &amp; Commands</a></li>"
           "<li><a href=\"uranium://platforms\">Cross-Platform Build Guide (Unix/Linux/macOS/Android/iOS/Windows)</a></li>"
           "<li><a href=\"uranium://config\">Active Build &amp; Locale Configuration</a></li>"
           "<li><a href=\"https://example.com\">Open example.com</a></li>"
           "<li>Tip: type <strong>window https://youtube.com</strong> to open Uranium's embedded web window.</li>"
           "</ul></body></html>";
  }
  if (strcmp(url, "uranium://docs") == 0) {
    return "<html><head><title>Uranium Commands</title></head><body>"
           "<h1>Uranium Commands</h1>"
           "<ul>"
           "<li>open &lt;url&gt; — Open http://, https://, or uranium:// page in terminal</li>"
           "<li>window [url] — Open Uranium's embedded web window (WKWebView / WebKitGTK / Win32)</li>"
           "<li>links — List all numbered links on the active page</li>"
           "<li>&lt;n&gt; or follow &lt;n&gt; — Navigate directly to link number n</li>"
           "<li>back / forward / reload — History navigation</li>"
           "<li>find &lt;text&gt; — Search text on current page</li>"
           "<li>bookmark / bookmarks — Save and view bookmarks</li>"
           "<li>lang [code|auto] — Inspect or switch language (auto = host OS locale)</li>"
           "<li>config — Inspect platform, compiler, window backend, and config.h/Makefile mode</li>"
           "<li>logo / clear / help / quit</li>"
           "</ul>"
           "<p><a href=\"uranium://home\">Back to Home</a></p></body></html>";
  }
  if (strcmp(url, "uranium://platforms") == 0) {
    return "<html><head><title>Cross-Platform Builds</title></head><body>"
           "<h1>Cross-Platform Build Matrix</h1>"
           "<ul>"
           "<li>Linux / Unix / BSD: ./configure &amp;&amp; make &amp;&amp; sudo make install</li>"
           "<li>macOS: ./configure --target=macos &amp;&amp; make &amp;&amp; sudo make install</li>"
           "<li>Android (Termux / NDK): ./configure --target=android &amp;&amp; make</li>"
           "<li>iOS (iSH / Xcode SDK): ./configure --target=ios &amp;&amp; make</li>"
           "<li>Windows (MSVC / MinGW via config.h): build.bat OR nmake -f Makefile.win</li>"
           "</ul>"
           "<p><a href=\"uranium://home\">Back to Home</a></p></body></html>";
  }
  if (strcmp(url, "uranium://config") == 0) {
    return "<html><head><title>Uranium Config</title></head><body>"
           "<h1>Build Configuration</h1>"
           "<p>Run the 'config' command in the prompt for live OS, locale, and window backend details.</p>"
           "<p><a href=\"uranium://home\">Back to Home</a></p></body></html>";
  }
  if (strcmp(url, "uranium://license") == 0) {
    return "<html><head><title>Uranium License (MIT)</title></head><body>"
           "<h1>MIT License</h1>"
           "<p>Copyright (c) 2026 Uranium Project Contributors.</p>"
           "<p>Permission is hereby granted, free of charge, to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software.</p>"
           "<p>Full text: LICENSE</p>"
           "<p><a href=\"uranium://home\">Back to Home</a></p></body></html>";
  }
  if (strcmp(url, "uranium://manual") == 0) {
    return "<html><head><title>Uranium User Manual</title></head><body>"
           "<h1>Uranium User Manual</h1>"
           "<ul>"
           "<li>POSIX build: ./configure &amp;&amp; make &amp;&amp; sudo make install</li>"
           "<li>Windows build: build.bat or nmake -f Makefile.win (reads config.h)</li>"
           "<li>Embedded web window: uranium window [url]  or  uranium --window [url]</li>"
           "<li>UNIX man page: man uranium (man/uranium.1)</li>"
           "</ul>"
           "<p><a href=\"uranium://man\">View uranium.1</a> · <a href=\"uranium://home\">Home</a></p></body></html>";
  }
  if (strcmp(url, "uranium://man") == 0) {
    return "<html><head><title>uranium(1) Manual</title></head><body>"
           "<h1>URANIUM(1) — User Commands</h1>"
           "<p>NAME: uranium - cross-platform terminal web browser with embedded web window.</p>"
           "<p>SYNOPSIS: uranium [-w|--window|window] [--dump URL] [--lang] [--logo] [-v|--version] [-h|--help|help] [URL]</p>"
           "<p>Full troff source: man/uranium.1</p>"
           "<p><a href=\"uranium://home\">Back to Home</a></p></body></html>";
  }
  if (strcmp(url, "uranium://agents") == 0) {
    return "<html><head><title>agents.md</title></head><body>"
           "<h1>agents.md — Contributor Guidelines</h1>"
           "<ul>"
           "<li>Keep host system locale detection automatic.</li>"
           "<li>Maintain POSIX configure/Makefile and Windows config.h parity.</li>"
           "<li>Never invoke an external browser; use src/window.c and src/window_macos.m / src/window_ios.m.</li>"
           "<li>Keep MANUAL.md, man/uranium.1, config.h, and main.c in sync.</li>"
           "</ul>"
           "<p><a href=\"uranium://home\">Back to Home</a></p></body></html>";
  }
  return NULL;
}

static void print_page(const UraniumState *st) {
  const char *amber = st->use_color ? "\033[38;2;245;166;35m" : "";
  const char *dim   = st->use_color ? "\033[38;2;148;163;184m" : "";
  const char *bold  = st->use_color ? "\033[1m" : "";
  const char *reset = st->use_color ? "\033[0m" : "";

  printf("\n%s%s%s  %s(%s)%s\n", bold, st->page.title[0] ? st->page.title : st->current_url, reset, dim, st->current_url, reset);
  for (int i = 0; i < (st->width < 72 ? st->width : 72); i++) printf("%s─%s", dim, reset);
  printf("\n%s\n", st->page.body ? st->page.body : "");
  if (st->page.link_count > 0) {
    printf("%s[%d links · %s]%s\n", amber, st->page.link_count, uranium_tr(U_STR_LINKS_HEADER), reset);
  }
  if (has_native_webview() &&
      (strncmp(st->current_url, "http://", 7) == 0 || strncmp(st->current_url, "https://", 8) == 0)) {
    printf("%sTip: run 'window %s' to render this page in Uranium's embedded web window.%s\n", dim, st->current_url, reset);
  }
}

static int navigate(UraniumState *st, const char *url, int push_history) {
  char full[URANIUM_MAX_URL];
  if (normalize_url(url, full, sizeof(full)) != 0) {
    fprintf(stderr, "%s\n", uranium_tr(U_STR_ERR_URL));
    return -1;
  }

  const char *builtin = uranium_builtin_page_html(full);
  uranium_page_free(&st->page);
  if (builtin) {
    uranium_html_render(builtin, full, st->width, &st->page);
  } else {
    printf("%s %s...\n", uranium_tr(U_STR_LOADING), full);
    UraniumResponse res;
    if (uranium_http_get(full, &res) != 0) {
      fprintf(stderr, "%s: %s\n", uranium_tr(U_STR_ERR_FETCH), res.error);
      uranium_response_free(&res);
      return -1;
    }
    uranium_html_render(res.body ? res.body : "", full, st->width, &st->page);
    uranium_response_free(&res);
  }

  snprintf(st->current_url, sizeof(st->current_url), "%s", full);
  if (push_history && st->hist_idx + 1 < URANIUM_MAX_HISTORY) {
    st->hist_idx++;
    snprintf(st->history[st->hist_idx], URANIUM_MAX_URL, "%s", full);
    st->hist_len = st->hist_idx + 1;
  }
  return 0;
}

static void launch_window_for_url(UraniumState *st, const char *raw_url) {
  char full[URANIUM_MAX_URL];
  if (raw_url && raw_url[0]) {
    if (normalize_url(raw_url, full, sizeof(full)) != 0) {
      fprintf(stderr, "%s\n", uranium_tr(U_STR_ERR_URL));
      return;
    }
  } else if (st->current_url[0]) {
    snprintf(full, sizeof(full), "%s", st->current_url);
  } else {
    snprintf(full, sizeof(full), "%s", URANIUM_DEFAULT_HOME);
  }

  int is_http = (strncmp(full, "http://", 7) == 0 || strncmp(full, "https://", 8) == 0);
  if (is_http && has_native_webview()) {
    /* Open Uranium's embedded window directly across Linux, Unix, macOS, Windows, and iOS. */
    UraniumWindowSpec spec = {1120, 740, full, full, NULL};
    uranium_open_window(&spec);
    return;
  }

  if (navigate(st, full, 1) == 0) {
    UraniumWindowSpec spec = {1120, 740, st->page.title, st->current_url, st->page.body};
    uranium_open_window(&spec);
  }
}

static void print_config(const UraniumState *st) {
  printf("\n%s\n", uranium_tr(U_STR_CONFIG_HEADER));
  printf("  App:          %s (%s · no official release)\n", URANIUM_NAME, URANIUM_VERSION);
  printf("  Platform:     %s\n", URANIUM_OS_NAME);
  printf("  Build system: %s\n", URANIUM_BUILD_SYSTEM);
  printf("  %s: %s (%s)\n", uranium_tr(U_STR_LANG_CURRENT), uranium_get_lang(), uranium_get_raw_locale());
  printf("  Terminal:     %d columns\n", st->width);
  printf("  Web window:   %s\n", uranium_window_backend());
#if defined(URANIUM_USE_WINHTTP)
  printf("  Transport:    WinHTTP (TLS 1.2/1.3)\n");
#elif defined(URANIUM_USE_CURL)
  printf("  Transport:    libcurl\n");
#else
  printf("  Transport:    POSIX sockets (HTTP)\n");
#endif
  printf("\n");
}

static void print_help(void) {
  printf("\n%s\n", uranium_tr(U_STR_HELP_HEADER));
#define SHOW_CMD(id, name, alias, shortk, arg) \
  printf("  %-12s %-12s %s\n", name, arg, alias[0] ? alias : "");
  URANIUM_COMMAND_TABLE(SHOW_CMD)
#undef SHOW_CMD
  printf("\n");
}

static void print_cli_usage(void) {
  uranium_print_logo(uranium_is_tty());
  printf("Usage: uranium [COMMAND|OPTIONS] [URL]\n\n");
  printf("  window [url]   Open Uranium embedded web window (no external browser)\n");
  printf("  -w, --window   Same as 'window'\n");
  printf("  open <url>     Browse URL in terminal\n");
  printf("  --dump <url>   Render URL as plain text and exit\n");
  printf("  lang, --lang   Print detected machine system locale\n");
  printf("  logo, --logo   Print Uranium crystal logo in terminal\n");
  printf("  version, -v    Print version, platform, and window backend\n");
  printf("  help, -h       Show this help text\n\n");
  printf("Example:\n");
  printf("  uranium window https://youtube.com\n\n");
}

static void trim(char *s) {
  size_t len = strlen(s);
  while (len > 0 && isspace((unsigned char)s[len - 1])) s[--len] = '\0';
  char *start = s;
  while (*start && isspace((unsigned char)*start)) start++;
  if (start != s) memmove(s, start, strlen(start) + 1);
}

int main(int argc, char **argv) {
  uranium_enable_vt();
  uranium_detect_system_lang();

  int dump_mode = 0;
  int window_mode = 0;
  const char *start_url = URANIUM_DEFAULT_HOME;

  for (int i = 1; i < argc; i++) {
    if (strcmp(argv[i], "--version") == 0 || strcmp(argv[i], "-v") == 0 || strcmp(argv[i], "version") == 0) {
      printf("%s (%s · no official release · %s · %s · %s)\n", URANIUM_NAME, URANIUM_VERSION, URANIUM_OS_NAME, URANIUM_BUILD_SYSTEM, uranium_window_backend());
      return 0;
    } else if (strcmp(argv[i], "--logo") == 0 || strcmp(argv[i], "logo") == 0) {
      uranium_print_logo(uranium_is_tty());
      return 0;
    } else if (strcmp(argv[i], "--lang") == 0 || strcmp(argv[i], "lang") == 0) {
      printf("%s (%s)\n", uranium_get_lang(), uranium_get_raw_locale());
      return 0;
    } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "help") == 0) {
      print_cli_usage();
      return 0;
    } else if (strcmp(argv[i], "--window") == 0 || strcmp(argv[i], "-w") == 0 ||
               strcmp(argv[i], "window") == 0 || strcmp(argv[i], "win") == 0 || strcmp(argv[i], "gui") == 0) {
      window_mode = 1;
    } else if (strcmp(argv[i], "--dump") == 0) {
      dump_mode = 1;
    } else if (strcmp(argv[i], "open") == 0 || strcmp(argv[i], "go") == 0) {
      if (i + 1 < argc) start_url = argv[++i];
    } else {
      start_url = argv[i];
    }
  }

  UraniumState st;
  memset(&st, 0, sizeof(st));
  st.hist_idx = -1;
  st.use_color = dump_mode ? 0 : uranium_is_tty();
  st.width = uranium_term_width();

  if (window_mode) {
    launch_window_for_url(&st, start_url);
    uranium_page_free(&st.page);
    return 0;
  }

  if (dump_mode) {
    if (navigate(&st, start_url, 1) == 0) {
      print_page(&st);
    }
    uranium_page_free(&st.page);
    return 0;
  }

  uranium_print_logo(st.use_color);
  printf("  %s  ·  %s: %s\n", uranium_tr(U_STR_TAGLINE), uranium_tr(U_STR_LANG_CURRENT), uranium_get_raw_locale());
  printf("  %s\n", uranium_tr(U_STR_PROMPT_HINT));

  if (navigate(&st, start_url, 1) == 0) {
    print_page(&st);
  }

  char line[1024];
  const char *amber = st.use_color ? "\033[38;2;245;166;35m" : "";
  const char *reset = st.use_color ? "\033[0m" : "";

  for (;;) {
    printf("\n%suranium>%s ", amber, reset);
    fflush(stdout);
    if (!fgets(line, sizeof(line), stdin)) break;
    trim(line);
    if (!line[0]) continue;

    /* Numeric shortcut to follow link [n] */
    char *endptr = NULL;
    long idx = strtol(line, &endptr, 10);
    if (*endptr == '\0' && idx >= 1 && idx <= st.page.link_count) {
      if (navigate(&st, st.page.links[idx - 1].href, 1) == 0) print_page(&st);
      continue;
    }

    if (strcmp(line, "quit") == 0 || strcmp(line, "exit") == 0 || strcmp(line, "q") == 0) {
      break;
    } else if (strcmp(line, "help") == 0 || strcmp(line, "?") == 0) {
      print_help();
    } else if (strcmp(line, "logo") == 0) {
      uranium_print_logo(st.use_color);
    } else if (strcmp(line, "config") == 0 || strcmp(line, "info") == 0) {
      print_config(&st);
    } else if (strcmp(line, "window") == 0 || strcmp(line, "win") == 0 || strcmp(line, "w") == 0 ||
               strcmp(line, "gui") == 0 ||
               strncmp(line, "window ", 7) == 0 || strncmp(line, "win ", 4) == 0 ||
               strncmp(line, "gui ", 4) == 0) {
      const char *arg = NULL;
      if (strncmp(line, "window ", 7) == 0) arg = line + 7;
      else if (strncmp(line, "win ", 4) == 0) arg = line + 4;
      else if (strncmp(line, "gui ", 4) == 0) arg = line + 4;
      launch_window_for_url(&st, arg);
    } else if (strcmp(line, "clear") == 0 || strcmp(line, "cls") == 0) {
      printf("\033[2J\033[H");
    } else if (strcmp(line, "links") == 0 || strcmp(line, "ls") == 0 || strcmp(line, "l") == 0) {
      printf("\n%s:\n", uranium_tr(U_STR_LINKS_HEADER));
      for (int i = 0; i < st.page.link_count; i++) {
        printf("  [%d] %s -> %s\n", i + 1, st.page.links[i].text, st.page.links[i].href);
      }
    } else if (strcmp(line, "back") == 0 || strcmp(line, "b") == 0) {
      if (st.hist_idx > 0) {
        st.hist_idx--;
        if (navigate(&st, st.history[st.hist_idx], 0) == 0) print_page(&st);
      } else {
        printf("%s\n", uranium_tr(U_STR_NO_HISTORY));
      }
    } else if (strcmp(line, "forward") == 0 || strcmp(line, "f") == 0) {
      if (st.hist_idx + 1 < st.hist_len) {
        st.hist_idx++;
        if (navigate(&st, st.history[st.hist_idx], 0) == 0) print_page(&st);
      } else {
        printf("%s\n", uranium_tr(U_STR_NO_HISTORY));
      }
    } else if (strcmp(line, "reload") == 0 || strcmp(line, "r") == 0) {
      if (navigate(&st, st.current_url, 0) == 0) print_page(&st);
    } else if (strcmp(line, "bookmark") == 0 || strcmp(line, "bm") == 0) {
      if (st.bm_count < URANIUM_MAX_BOOKMARKS) {
        snprintf(st.bookmarks[st.bm_count++], URANIUM_MAX_URL, "%s", st.current_url);
        printf("%s: %s\n", uranium_tr(U_STR_BOOKMARK_ADDED), st.current_url);
      }
    } else if (strcmp(line, "bookmarks") == 0 || strcmp(line, "bms") == 0) {
      if (st.bm_count == 0) {
        printf("%s\n", uranium_tr(U_STR_NO_BOOKMARKS));
      } else {
        for (int i = 0; i < st.bm_count; i++) printf("  [%d] %s\n", i + 1, st.bookmarks[i]);
      }
    } else if (strcmp(line, "history") == 0 || strcmp(line, "hist") == 0) {
      for (int i = 0; i < st.hist_len; i++) {
        printf("  %c %s\n", i == st.hist_idx ? '>' : ' ', st.history[i]);
      }
    } else if (strncmp(line, "lang", 4) == 0) {
      char *arg = line + 4;
      while (*arg && isspace((unsigned char)*arg)) arg++;
      if (*arg) {
        uranium_set_lang(arg);
        printf("%s: %s (%s)\n", uranium_tr(U_STR_LANG_SET), uranium_get_lang(), uranium_get_raw_locale());
      } else {
        printf("%s: %s (%s)\n", uranium_tr(U_STR_LANG_CURRENT), uranium_get_lang(), uranium_get_raw_locale());
      }
    } else if (strncmp(line, "follow ", 7) == 0) {
      int n = atoi(line + 7);
      if (n >= 1 && n <= st.page.link_count) {
        if (navigate(&st, st.page.links[n - 1].href, 1) == 0) print_page(&st);
      } else {
        printf("%s\n", uranium_tr(U_STR_ERR_NO_LINK));
      }
    } else if (strncmp(line, "find ", 5) == 0 || line[0] == '/') {
      const char *q = line[0] == '/' ? line + 1 : line + 5;
      int hits = 0;
      const char *body = st.page.body ? st.page.body : "";
      const char *ls = body;
      while (*ls) {
        const char *nl = strchr(ls, '\n');
        size_t len = nl ? (size_t)(nl - ls) : strlen(ls);
        char copy[512];
        size_t clen = len < sizeof(copy) - 1 ? len : sizeof(copy) - 1;
        memcpy(copy, ls, clen);
        copy[clen] = '\0';
        if (strstr(copy, q)) {
          printf("  %s\n", copy);
          hits++;
        }
        if (!nl) break;
        ls = nl + 1;
      }
      if (!hits) printf("%s\n", uranium_tr(U_STR_FIND_NONE));
    } else if (strncmp(line, "open ", 5) == 0 || strncmp(line, "go ", 3) == 0) {
      const char *url = strncmp(line, "open ", 5) == 0 ? line + 5 : line + 3;
      if (navigate(&st, url, 1) == 0) print_page(&st);
    } else {
      if (navigate(&st, line, 1) == 0) print_page(&st);
    }
  }

  printf("%s\n", uranium_tr(U_STR_GOODBYE));
  uranium_page_free(&st.page);
  return 0;
}

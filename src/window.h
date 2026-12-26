/*
 * window.h — Embedded native web window host for Uranium CLI.
 * Creates Uranium's own window surface directly inside the process on ALL platforms
 * (Linux, Unix/BSD, macOS, Windows, Android, iOS).
 * NEVER spawns an external browser (no xdg-open, open, start, or ShellExecute).
 */

#ifndef URANIUM_WINDOW_H
#define URANIUM_WINDOW_H

typedef struct {
  int width;
  int height;
  const char *title;
  const char *url;
  const char *rendered_text;
} UraniumWindowSpec;

/* Shared built-in page HTML lookup (used by Win32, headless, and interactive window loops). */
const char *uranium_builtin_page_html(const char *url);

/* Returns name of compiled-in embedded web window backend. */
const char *uranium_window_backend(void);

/* Open Uranium's own embedded web window for the requested URL / page. */
int uranium_open_window(const UraniumWindowSpec *spec);

#endif /* URANIUM_WINDOW_H */

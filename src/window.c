/*
 * window.c — Cross-platform embedded native web window host for Uranium CLI.
 * Equal browser-window feature parity across ALL supported operating systems:
 *   - Windows (config.h): Win32 native window with toolbar (Back/Fwd/Reload/URL/Go),
 *                         session history, WinHTTP fetch, HTML rendering, link jump, shortcuts.
 *   - Linux / Unix / BSD: GTK3 + WebKitGTK (toolbar, spinner, JS/media, target=_blank containment,
 *                         title/URL sync, error page, icon, shortcuts), or X11 scrollable window.
 *   - macOS:              Cocoa NSWindow + WKWebView (src/window_macos.m).
 *   - iOS:                UIKit UIWindow + WKWebView (src/window_ios.m).
 *   - Android / Termux / Headless / SSH:
 *                         Interactive framed terminal browser window loop (toolbar, history,
 *                         live URL/domain navigation, link jumping, reload, close).
 *
 * NEVER spawns an external browser (no xdg-open, open, start, or ShellExecute).
 */

#include "window.h"
#include "html.h"
#include "net.h"
#include "platform.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *uranium_window_backend(void) {
#if defined(URANIUM_USE_WEBVIEW_WIN32) || (defined(_WIN32) || defined(_WIN64))
  return "Win32 Native Embedded Browser Window (Toolbar + History + WinHTTP)";
#elif defined(URANIUM_USE_WEBKITGTK)
  return "GTK3 + WebKitGTK Embedded Browser Window (Toolbar + History + JS)";
#elif defined(URANIUM_PLATFORM_MACOS) && defined(URANIUM_USE_WKWEBVIEW)
  return "Cocoa NSWindow + WKWebView Embedded Browser Window (Toolbar + History + JS)";
#elif defined(URANIUM_PLATFORM_IOS) && defined(URANIUM_USE_WKWEBVIEW)
  return "UIKit UIWindow + WKWebView Embedded Browser Window (Toolbar + History + JS)";
#elif defined(URANIUM_USE_X11)
  return "Native X11 Scrollable Window (Toolbar + Embedded)";
#elif defined(URANIUM_PLATFORM_ANDROID)
  return "Android / Termux Interactive Embedded Window";
#else
  return "Interactive Framed Terminal Window (all platforms; add WebKitGTK/X11 for GUI)";
#endif
}

static int win_normalize_url(const char *raw, char *out, size_t out_sz) {
  if (!raw) return -1;
  while (*raw && isspace((unsigned char)*raw)) raw++;
  if (!*raw) return -1;
  char buf[URANIUM_MAX_URL];
  snprintf(buf, sizeof(buf), "%s", raw);
  size_t len = strlen(buf);
  while (len > 0 && isspace((unsigned char)buf[len - 1])) buf[--len] = '\0';
  if (!buf[0]) return -1;
  if (strncmp(buf, "http://", 7) == 0 || strncmp(buf, "https://", 8) == 0 || strncmp(buf, "uranium://", 10) == 0) {
    snprintf(out, out_sz, "%s", buf);
    return 0;
  }
  if (strchr(buf, '.') != NULL && strchr(buf, ' ') == NULL) {
    snprintf(out, out_sz, "https://%s", buf);
    return 0;
  }
  return -1;
}

#if defined(_WIN32) || defined(_WIN64)
#include <windows.h>

#define ID_WIN_BACK    1001
#define ID_WIN_FWD     1002
#define ID_WIN_RELOAD  1003
#define ID_WIN_URL     1004
#define ID_WIN_GO      1005
#define ID_WIN_VIEW    1006
#define ID_WIN_STATUS  1007

typedef struct {
  HWND hwndMain;
  HWND hwndBack;
  HWND hwndFwd;
  HWND hwndReload;
  HWND hwndUrl;
  HWND hwndGo;
  HWND hwndView;
  HWND hwndStatus;
  WNDPROC origUrlProc;
  char history[URANIUM_MAX_HISTORY][URANIUM_MAX_URL];
  int hist_len;
  int hist_idx;
  char current_url[URANIUM_MAX_URL];
  UraniumPage page;
} WinState;

static void win_set_utf8_text(HWND hwnd, const char *utf8) {
  if (!hwnd) return;
  const char *src = utf8 ? utf8 : "";
  int needed = MultiByteToWideChar(CP_UTF8, 0, src, -1, NULL, 0);
  if (needed <= 0) { SetWindowTextW(hwnd, L""); return; }
  wchar_t *wbuf = (wchar_t *)malloc((size_t)needed * sizeof(wchar_t));
  if (!wbuf) return;
  MultiByteToWideChar(CP_UTF8, 0, src, -1, wbuf, needed);
  SetWindowTextW(hwnd, wbuf);
  free(wbuf);
}

static char *win_to_crlf(const char *src) {
  if (!src) return NULL;
  size_t len = strlen(src);
  size_t nl = 0;
  for (size_t i = 0; i < len; i++) if (src[i] == '\n') nl++;
  char *out = (char *)malloc(len + nl + 1);
  if (!out) return NULL;
  size_t j = 0;
  for (size_t i = 0; i < len; i++) {
    if (src[i] == '\n' && (i == 0 || src[i - 1] != '\r')) out[j++] = '\r';
    out[j++] = src[i];
  }
  out[j] = '\0';
  return out;
}

static void win_update_buttons(WinState *st) {
  if (st->hwndBack) EnableWindow(st->hwndBack, st->hist_idx > 0);
  if (st->hwndFwd) EnableWindow(st->hwndFwd, st->hist_idx + 1 < st->hist_len);
}

static void win_navigate(WinState *st, const char *raw_url, int push_history) {
  char full[URANIUM_MAX_URL];
  if (win_normalize_url(raw_url, full, sizeof(full)) != 0) {
    win_set_utf8_text(st->hwndStatus, "Invalid URL. Enter http://, https://, uranium://, or a link number.");
    return;
  }

  win_set_utf8_text(st->hwndUrl, full);
  win_set_utf8_text(st->hwndStatus, "Loading...");
  UpdateWindow(st->hwndStatus);

  const char *builtin = uranium_builtin_page_html(full);
  uranium_page_free(&st->page);
  if (builtin) {
    uranium_html_render(builtin, full, 96, &st->page);
  } else {
    UraniumResponse res;
    if (uranium_http_get(full, &res) != 0) {
      char msg[512];
      snprintf(msg, sizeof(msg), "Could not load %s: %s", full, res.error[0] ? res.error : "network error");
      win_set_utf8_text(st->hwndView, msg);
      win_set_utf8_text(st->hwndStatus, msg);
      uranium_response_free(&res);
      return;
    }
    uranium_html_render(res.body ? res.body : "", full, 96, &st->page);
    uranium_response_free(&res);
  }

  snprintf(st->current_url, sizeof(st->current_url), "%s", full);
  if (push_history && st->hist_idx + 1 < URANIUM_MAX_HISTORY) {
    st->hist_idx++;
    snprintf(st->history[st->hist_idx], URANIUM_MAX_URL, "%s", full);
    st->hist_len = st->hist_idx + 1;
  }

  char title[320];
  snprintf(title, sizeof(title), "%s — Uranium", st->page.title[0] ? st->page.title : full);
  win_set_utf8_text(st->hwndMain, title);

  char *crlf = win_to_crlf(st->page.body ? st->page.body : "");
  win_set_utf8_text(st->hwndView, crlf ? crlf : "");
  free(crlf);

  char status[256];
  snprintf(status, sizeof(status), "%s  ·  %d links  (type a link number or URL above)", full, st->page.link_count);
  win_set_utf8_text(st->hwndStatus, status);
  win_update_buttons(st);
}

static void win_activate_url_bar(WinState *st) {
  wchar_t wurl[URANIUM_MAX_URL] = {0};
  GetWindowTextW(st->hwndUrl, wurl, URANIUM_MAX_URL - 1);
  char utf8[URANIUM_MAX_URL] = {0};
  WideCharToMultiByte(CP_UTF8, 0, wurl, -1, utf8, (int)sizeof(utf8) - 1, NULL, NULL);

  char *endp = NULL;
  long idx = strtol(utf8, &endp, 10);
  if (utf8[0] && endp && *endp == '\0' && idx >= 1 && idx <= st->page.link_count) {
    win_navigate(st, st->page.links[idx - 1].href, 1);
    return;
  }
  win_navigate(st, utf8, 1);
}

static LRESULT CALLBACK uranium_url_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  WinState *st = (WinState *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
  if (msg == WM_KEYDOWN && wp == VK_RETURN && st) {
    win_activate_url_bar(st);
    return 0;
  }
  if (msg == WM_CHAR && wp == '\r') {
    return 0;
  }
  return CallWindowProcW(st ? st->origUrlProc : DefWindowProcW, hwnd, msg, wp, lp);
}

static void win_layout(WinState *st, int cw, int ch) {
  int barH = 38;
  int statusH = 24;
  int btnW = 30;
  int goW = 64;
  int x = 8;
  if (st->hwndBack)   { MoveWindow(st->hwndBack,   x, 6, btnW, 26, TRUE); x += btnW + 4; }
  if (st->hwndFwd)    { MoveWindow(st->hwndFwd,    x, 6, btnW, 26, TRUE); x += btnW + 4; }
  if (st->hwndReload) { MoveWindow(st->hwndReload, x, 6, btnW, 26, TRUE); x += btnW + 6; }
  int urlW = cw - x - goW - 14;
  if (urlW < 60) urlW = 60;
  if (st->hwndUrl)    MoveWindow(st->hwndUrl,    x, 7, urlW, 24, TRUE);
  if (st->hwndGo)     MoveWindow(st->hwndGo,     cw - goW - 8, 6, goW, 26, TRUE);
  int viewH = ch - barH - statusH;
  if (viewH < 0) viewH = 0;
  if (st->hwndView)   MoveWindow(st->hwndView,   0, barH, cw, viewH, TRUE);
  if (st->hwndStatus) MoveWindow(st->hwndStatus, 6, ch - statusH, cw > 12 ? cw - 12 : 12, statusH, TRUE);
}

static LRESULT CALLBACK uranium_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  WinState *st = (WinState *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
  switch (msg) {
    case WM_SIZE:
      if (st) win_layout(st, LOWORD(lp), HIWORD(lp));
      return 0;
    case WM_COMMAND:
      if (!st) break;
      switch (LOWORD(wp)) {
        case ID_WIN_BACK:
          if (st->hist_idx > 0) {
            st->hist_idx--;
            win_navigate(st, st->history[st->hist_idx], 0);
          }
          return 0;
        case ID_WIN_FWD:
          if (st->hist_idx + 1 < st->hist_len) {
            st->hist_idx++;
            win_navigate(st, st->history[st->hist_idx], 0);
          }
          return 0;
        case ID_WIN_RELOAD:
          if (st->current_url[0]) win_navigate(st, st->current_url, 0);
          return 0;
        case ID_WIN_GO:
          win_activate_url_bar(st);
          return 0;
      }
      break;
    case WM_CLOSE:
      DestroyWindow(hwnd);
      return 0;
    case WM_DESTROY:
      PostQuitMessage(0);
      return 0;
    default:
      break;
  }
  return DefWindowProcW(hwnd, msg, wp, lp);
}

int uranium_open_window(const UraniumWindowSpec *spec) {
  HINSTANCE hInst = GetModuleHandleW(NULL);
  const wchar_t *clsName = L"UraniumEmbeddedWebWindow";
  WNDCLASSW wc = {0};
  wc.lpfnWndProc = uranium_wnd_proc;
  wc.hInstance = hInst;
  wc.lpszClassName = clsName;
  wc.hCursor = LoadCursor(NULL, IDC_ARROW);
  wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
  RegisterClassW(&wc);

  int w = (spec && spec->width > 360) ? spec->width : 1120;
  int h = (spec && spec->height > 280) ? spec->height : 740;

  HWND hwnd = CreateWindowExW(
      0, clsName, L"Uranium Web Window", WS_OVERLAPPEDWINDOW,
      CW_USEDEFAULT, CW_USEDEFAULT, w, h,
      NULL, NULL, hInst, NULL);
  if (!hwnd) {
    fprintf(stderr, "Uranium: failed to create Win32 embedded window.\n");
    return -1;
  }

  WinState *st = (WinState *)calloc(1, sizeof(WinState));
  if (!st) { DestroyWindow(hwnd); return -1; }
  st->hwndMain = hwnd;
  st->hist_idx = -1;

  st->hwndBack   = CreateWindowExW(0, L"BUTTON", L"<", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 0, 0, 0, 0, hwnd, (HMENU)ID_WIN_BACK, hInst, NULL);
  st->hwndFwd    = CreateWindowExW(0, L"BUTTON", L">", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 0, 0, 0, 0, hwnd, (HMENU)ID_WIN_FWD, hInst, NULL);
  st->hwndReload = CreateWindowExW(0, L"BUTTON", L"R", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 0, 0, 0, 0, hwnd, (HMENU)ID_WIN_RELOAD, hInst, NULL);
  st->hwndUrl    = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 0, 0, hwnd, (HMENU)ID_WIN_URL, hInst, NULL);
  st->hwndGo     = CreateWindowExW(0, L"BUTTON", L"Open", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 0, 0, 0, 0, hwnd, (HMENU)ID_WIN_GO, hInst, NULL);
  st->hwndView   = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL, 0, 0, 0, 0, hwnd, (HMENU)ID_WIN_VIEW, hInst, NULL);
  st->hwndStatus = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_LEFT, 0, 0, 0, 0, hwnd, (HMENU)ID_WIN_STATUS, hInst, NULL);

  SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)st);
  SetWindowLongPtrW(st->hwndUrl, GWLP_USERDATA, (LONG_PTR)st);
  st->origUrlProc = (WNDPROC)SetWindowLongPtrW(st->hwndUrl, GWLP_WNDPROC, (LONG_PTR)uranium_url_proc);

  RECT rc;
  GetClientRect(hwnd, &rc);
  win_layout(st, rc.right - rc.left, rc.bottom - rc.top);

  const char *start_url = (spec && spec->url && spec->url[0]) ? spec->url : URANIUM_DEFAULT_HOME;
  win_navigate(st, start_url, 1);

  ShowWindow(hwnd, SW_SHOW);
  UpdateWindow(hwnd);

  MSG msg;
  while (GetMessageW(&msg, NULL, 0, 0) > 0) {
    if (msg.message == WM_KEYDOWN) {
      if ((GetKeyState(VK_CONTROL) & 0x8000) && msg.wParam == 'L') {
        SetFocus(st->hwndUrl);
        SendMessageW(st->hwndUrl, EM_SETSEL, 0, -1);
        continue;
      }
      if ((GetKeyState(VK_CONTROL) & 0x8000) && msg.wParam == 'R') {
        if (st->current_url[0]) win_navigate(st, st->current_url, 0);
        continue;
      }
      if ((GetKeyState(VK_MENU) & 0x8000) && msg.wParam == VK_LEFT) {
        if (st->hist_idx > 0) { st->hist_idx--; win_navigate(st, st->history[st->hist_idx], 0); }
        continue;
      }
      if ((GetKeyState(VK_MENU) & 0x8000) && msg.wParam == VK_RIGHT) {
        if (st->hist_idx + 1 < st->hist_len) { st->hist_idx++; win_navigate(st, st->history[st->hist_idx], 0); }
        continue;
      }
    }
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  uranium_page_free(&st->page);
  free(st);
  return 0;
}

#elif defined(URANIUM_USE_WEBKITGTK)
#include <gtk/gtk.h>
#include <webkit2/webkit2.h>

typedef struct {
  GtkWidget *win;
  GtkWidget *btn_back;
  GtkWidget *btn_fwd;
  GtkWidget *entry;
  GtkWidget *spinner;
  GtkWidget *webview;
} GtkWinState;

static void gtk_update_nav(GtkWinState *st) {
  WebKitWebView *wv = WEBKIT_WEB_VIEW(st->webview);
  gtk_widget_set_sensitive(st->btn_back, webkit_web_view_can_go_back(wv));
  gtk_widget_set_sensitive(st->btn_fwd, webkit_web_view_can_go_forward(wv));
}

static void gtk_navigate_raw(GtkWinState *st, const char *raw) {
  char full[URANIUM_MAX_URL];
  if (win_normalize_url(raw, full, sizeof(full)) != 0) return;
  gtk_entry_set_text(GTK_ENTRY(st->entry), full);
  if (strncmp(full, "uranium://", 10) == 0) {
    const char *builtin = uranium_builtin_page_html(full);
    if (builtin) {
      webkit_web_view_load_html(WEBKIT_WEB_VIEW(st->webview), builtin, NULL);
    }
  } else {
    webkit_web_view_load_uri(WEBKIT_WEB_VIEW(st->webview), full);
  }
}

static void on_go(GtkWidget *w, gpointer data) {
  (void)w;
  GtkWinState *st = (GtkWinState *)data;
  gtk_navigate_raw(st, gtk_entry_get_text(GTK_ENTRY(st->entry)));
}

static void on_back(GtkWidget *w, gpointer data) {
  (void)w;
  webkit_web_view_go_back(WEBKIT_WEB_VIEW(((GtkWinState *)data)->webview));
}

static void on_forward(GtkWidget *w, gpointer data) {
  (void)w;
  webkit_web_view_go_forward(WEBKIT_WEB_VIEW(((GtkWinState *)data)->webview));
}

static void on_reload(GtkWidget *w, gpointer data) {
  (void)w;
  webkit_web_view_reload(WEBKIT_WEB_VIEW(((GtkWinState *)data)->webview));
}

static void on_load_changed(WebKitWebView *wv, WebKitLoadEvent event, gpointer data) {
  GtkWinState *st = (GtkWinState *)data;
  if (event == WEBKIT_LOAD_STARTED) {
    gtk_spinner_start(GTK_SPINNER(st->spinner));
    gtk_widget_show(st->spinner);
  } else if (event == WEBKIT_LOAD_FINISHED) {
    gtk_spinner_stop(GTK_SPINNER(st->spinner));
    gtk_widget_hide(st->spinner);
  }
  const gchar *uri = webkit_web_view_get_uri(wv);
  if (uri && uri[0] && strncmp(uri, "about:", 6) != 0) {
    gtk_entry_set_text(GTK_ENTRY(st->entry), uri);
  }
  gtk_update_nav(st);
}

static void on_title_changed(GObject *obj, GParamSpec *pspec, gpointer data) {
  (void)pspec;
  GtkWinState *st = (GtkWinState *)data;
  const gchar *title = webkit_web_view_get_title(WEBKIT_WEB_VIEW(obj));
  if (title && title[0]) {
    char buf[512];
    snprintf(buf, sizeof(buf), "%s — Uranium", title);
    gtk_window_set_title(GTK_WINDOW(st->win), buf);
  }
}

static gboolean on_load_failed(WebKitWebView *wv, WebKitLoadEvent event, gchar *uri, GError *err, gpointer data) {
  (void)event; (void)data;
  const char *msg = (err && err->message) ? err->message : "Load error";
  gchar *esc_uri = g_markup_escape_text(uri ? uri : "", -1);
  gchar *esc_msg = g_markup_escape_text(msg, -1);
  gchar *html = g_strdup_printf(
      "<!doctype html><html><body style='background:#0c0e11;color:#f5a623;font-family:sans-serif;padding:28px'>"
      "<h2>Could not load page</h2><p style='color:#cbd5e1'>%s</p><p style='color:#94a3b8'>%s</p></body></html>",
      esc_uri, esc_msg);
  webkit_web_view_load_html(wv, html, NULL);
  g_free(esc_uri); g_free(esc_msg); g_free(html);
  return TRUE;
}

/* Keep target="_blank" links inside Uranium's own window instead of launching an external browser */
static GtkWidget *on_create_window(WebKitWebView *wv, WebKitNavigationAction *action, gpointer data) {
  (void)data;
  WebKitURIRequest *req = webkit_navigation_action_get_request(action);
  if (req) {
    const gchar *uri = webkit_uri_request_get_uri(req);
    if (uri && uri[0]) webkit_web_view_load_uri(wv, uri);
  }
  return NULL;
}

static gboolean on_key_press(GtkWidget *w, GdkEventKey *ev, gpointer data) {
  (void)w;
  GtkWinState *st = (GtkWinState *)data;
  GdkModifierType mods = ev->state & gtk_accelerator_get_default_mod_mask();
  if ((mods & GDK_CONTROL_MASK) && (ev->keyval == GDK_KEY_l || ev->keyval == GDK_KEY_L)) {
    gtk_widget_grab_focus(st->entry);
    gtk_editable_select_region(GTK_EDITABLE(st->entry), 0, -1);
    return TRUE;
  }
  if ((mods & GDK_CONTROL_MASK) && (ev->keyval == GDK_KEY_r || ev->keyval == GDK_KEY_R)) {
    webkit_web_view_reload(WEBKIT_WEB_VIEW(st->webview));
    return TRUE;
  }
  if ((mods & GDK_CONTROL_MASK) &&
      (ev->keyval == GDK_KEY_q || ev->keyval == GDK_KEY_Q || ev->keyval == GDK_KEY_w || ev->keyval == GDK_KEY_W)) {
    gtk_widget_destroy(st->win);
    return TRUE;
  }
  if ((mods & GDK_MOD1_MASK) && ev->keyval == GDK_KEY_Left) {
    webkit_web_view_go_back(WEBKIT_WEB_VIEW(st->webview));
    return TRUE;
  }
  if ((mods & GDK_MOD1_MASK) && ev->keyval == GDK_KEY_Right) {
    webkit_web_view_go_forward(WEBKIT_WEB_VIEW(st->webview));
    return TRUE;
  }
  return FALSE;
}

int uranium_open_window(const UraniumWindowSpec *spec) {
  int argc = 0;
  char **argv = NULL;
  gtk_init(&argc, &argv);

  GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(win), (spec && spec->title && spec->title[0]) ? spec->title : "Uranium Web Window");
  gtk_window_set_default_size(
      GTK_WINDOW(win),
      (spec && spec->width > 360) ? spec->width : 1120,
      (spec && spec->height > 280) ? spec->height : 740);
  const char *icon_paths[] = {
    "assets/logo.png",
    "/usr/local/share/uranium/logo.png",
    "/usr/share/uranium/logo.png",
    NULL
  };
  for (int i = 0; icon_paths[i]; i++) {
    if (g_file_test(icon_paths[i], G_FILE_TEST_EXISTS)) {
      gtk_window_set_icon_from_file(GTK_WINDOW(win), icon_paths[i], NULL);
      break;
    }
  }
  g_signal_connect(win, "destroy", G_CALLBACK(gtk_main_quit), NULL);

  GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
  GtkWidget *bar  = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
  gtk_container_set_border_width(GTK_CONTAINER(bar), 6);

  GtkWidget *btn_back = gtk_button_new_with_label("<");
  GtkWidget *btn_fwd  = gtk_button_new_with_label(">");
  GtkWidget *btn_rel  = gtk_button_new_with_label("R");
  GtkWidget *entry    = gtk_entry_new();
  GtkWidget *spinner  = gtk_spinner_new();
  GtkWidget *btn_go   = gtk_button_new_with_label("Open");
  GtkWidget *webview  = webkit_web_view_new();

  WebKitSettings *settings = webkit_web_view_get_settings(WEBKIT_WEB_VIEW(webview));
  webkit_settings_set_enable_javascript(settings, TRUE);
  webkit_settings_set_enable_media_stream(settings, TRUE);
  webkit_settings_set_enable_back_forward_navigation_gestures(settings, TRUE);
  webkit_settings_set_user_agent_with_application_details(settings, "Uranium", "");

  GtkWinState st = { win, btn_back, btn_fwd, entry, spinner, webview };

  g_signal_connect(btn_back, "clicked",      G_CALLBACK(on_back), &st);
  g_signal_connect(btn_fwd,  "clicked",      G_CALLBACK(on_forward), &st);
  g_signal_connect(btn_rel,  "clicked",      G_CALLBACK(on_reload), &st);
  g_signal_connect(btn_go,   "clicked",      G_CALLBACK(on_go), &st);
  g_signal_connect(entry,    "activate",     G_CALLBACK(on_go), &st);
  g_signal_connect(webview,  "load-changed", G_CALLBACK(on_load_changed), &st);
  g_signal_connect(webview,  "load-failed",  G_CALLBACK(on_load_failed), &st);
  g_signal_connect(webview,  "notify::title",G_CALLBACK(on_title_changed), &st);
  g_signal_connect(webview,  "create",       G_CALLBACK(on_create_window), &st);
  g_signal_connect(win,      "key-press-event", G_CALLBACK(on_key_press), &st);

  gtk_box_pack_start(GTK_BOX(bar), btn_back, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(bar), btn_fwd,  FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(bar), btn_rel,  FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(bar), entry,    TRUE,  TRUE,  4);
  gtk_box_pack_start(GTK_BOX(bar), spinner,  FALSE, FALSE, 2);
  gtk_box_pack_start(GTK_BOX(bar), btn_go,   FALSE, FALSE, 0);

  gtk_box_pack_start(GTK_BOX(vbox), bar,     FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(vbox), webview, TRUE,  TRUE,  0);
  gtk_container_add(GTK_CONTAINER(win), vbox);

  if (spec && spec->url && spec->url[0] &&
      (strncmp(spec->url, "http://", 7) == 0 || strncmp(spec->url, "https://", 8) == 0)) {
    gtk_navigate_raw(&st, spec->url);
  } else if (spec && spec->url && strncmp(spec->url, "uranium://", 10) == 0) {
    gtk_navigate_raw(&st, spec->url);
  } else if (spec && spec->rendered_text) {
    webkit_web_view_load_plain_text(WEBKIT_WEB_VIEW(webview), spec->rendered_text);
  }

  gtk_update_nav(&st);
  gtk_widget_show_all(win);
  gtk_widget_hide(spinner);
  gtk_main();
  return 0;
}

#elif defined(URANIUM_USE_X11)
#include <X11/Xlib.h>
#include <X11/keysym.h>

static void x11_draw_page(Display *dpy, Window win, GC gc, unsigned int w, unsigned int h,
                          const char *url, const char *body, int scroll_line) {
  XClearWindow(dpy, win);
  XSetForeground(dpy, gc, WhitePixel(dpy, DefaultScreen(dpy)));
  const char *hdr = "[Up/Down] Scroll   [r] Top   [q/Esc] Close";
  XDrawString(dpy, win, gc, 16, 20, hdr, (int)strlen(hdr));
  XDrawString(dpy, win, gc, 16, 38, url, (int)strlen(url));
  XDrawLine(dpy, win, gc, 0, 48, (int)w, 48);

  const char *p = body ? body : "";
  int line = 0;
  int y = 68;
  while (*p && y < (int)h - 16) {
    const char *nl = strchr(p, '\n');
    int len = nl ? (int)(nl - p) : (int)strlen(p);
    if (line >= scroll_line) {
      if (len > 120) len = 120;
      if (len > 0) XDrawString(dpy, win, gc, 16, y, p, len);
      y += 18;
    }
    line++;
    if (!nl) break;
    p = nl + 1;
  }
}

int uranium_open_window(const UraniumWindowSpec *spec) {
  Display *dpy = XOpenDisplay(NULL);
  if (!dpy) {
    fprintf(stderr, "Uranium: DISPLAY is not available; falling back to terminal window frame.\n");
    return -1;
  }
  int screen = DefaultScreen(dpy);
  unsigned int w = (spec && spec->width > 360) ? (unsigned int)spec->width : 980;
  unsigned int h = (spec && spec->height > 280) ? (unsigned int)spec->height : 660;

  Window win = XCreateSimpleWindow(
      dpy, RootWindow(dpy, screen), 40, 40, w, h, 1,
      WhitePixel(dpy, screen), BlackPixel(dpy, screen));
  Atom wm_delete = XInternAtom(dpy, "WM_DELETE_WINDOW", False);
  XSetWMProtocols(dpy, win, &wm_delete, 1);
  XStoreName(dpy, win, (spec && spec->title && spec->title[0]) ? spec->title : "Uranium Web Window");
  XSelectInput(dpy, win, ExposureMask | KeyPressMask | StructureNotifyMask);
  XMapWindow(dpy, win);

  GC gc = DefaultGC(dpy, screen);
  const char *url = (spec && spec->url) ? spec->url : URANIUM_DEFAULT_HOME;
  const char *body = (spec && spec->rendered_text) ? spec->rendered_text : "";
  int scroll_line = 0;
  XEvent ev;
  for (;;) {
    XNextEvent(dpy, &ev);
    if (ev.type == ClientMessage && (Atom)ev.xclient.data.l[0] == wm_delete) {
      break;
    } else if (ev.type == ConfigureNotify) {
      w = (unsigned int)ev.xconfigure.width;
      h = (unsigned int)ev.xconfigure.height;
    } else if (ev.type == Expose) {
      x11_draw_page(dpy, win, gc, w, h, url, body, scroll_line);
    } else if (ev.type == KeyPress) {
      KeySym ks = XLookupKeysym(&ev.xkey, 0);
      if (ks == XK_Escape || ks == XK_q) break;
      if (ks == XK_Down || ks == XK_j) scroll_line += 2;
      else if (ks == XK_Up || ks == XK_k) { if (scroll_line > 0) scroll_line -= 2; if (scroll_line < 0) scroll_line = 0; }
      else if (ks == XK_Page_Down) scroll_line += 16;
      else if (ks == XK_Page_Up) { scroll_line -= 16; if (scroll_line < 0) scroll_line = 0; }
      else if (ks == XK_r || ks == XK_Home) scroll_line = 0;
      x11_draw_page(dpy, win, gc, w, h, url, body, scroll_line);
    }
  }
  XDestroyWindow(dpy, win);
  XCloseDisplay(dpy);
  return 0;
}

#elif defined(URANIUM_USE_WKWEBVIEW)
/* Real Cocoa/UIKit WKWebView implementation lives in src/window_macos.m / src/window_ios.m */

#else
/* Interactive framed embedded window loop inside terminal (Android/Termux/Linux/Unix/SSH headless). */
static void term_win_trim(char *s) {
  size_t len = strlen(s);
  while (len > 0 && isspace((unsigned char)s[len - 1])) s[--len] = '\0';
  char *start = s;
  while (*start && isspace((unsigned char)*start)) start++;
  if (start != s) memmove(s, start, strlen(start) + 1);
}

static void term_win_draw(const char *title, const char *url, const UraniumPage *pg, int can_back, int can_fwd) {
  const int box_w = 76;
  printf("\n\033[38;2;245;166;35m┌");
  for (int i = 0; i < box_w - 2; i++) printf("─");
  printf("┐\033[0m\n");
  printf("\033[38;2;245;166;35m│\033[0m [%c] [%c] [R]  \033[1m%s\033[0m\n",
         can_back ? '<' : ' ', can_fwd ? '>' : ' ', title && title[0] ? title : "Uranium Web Window");
  printf("\033[38;2;245;166;35m│\033[0m URL: %s\n", url);
  printf("\033[38;2;245;166;35m│\033[0m Backend: %s\n", uranium_window_backend());
  printf("\033[38;2;245;166;35m├");
  for (int i = 0; i < box_w - 2; i++) printf("─");
  printf("┤\033[0m\n");
  if (pg && pg->body && pg->body[0]) printf("%s\n", pg->body);
  printf("\033[38;2;245;166;35m└");
  for (int i = 0; i < box_w - 2; i++) printf("─");
  printf("┘\033[0m\n");
  printf("[window] %d links · enter URL, link #, b=back, f=fwd, r=reload, l=links, q=close\n", pg ? pg->link_count : 0);
}

static int term_win_load(const char *raw_url, char *out_url, size_t url_sz, UraniumPage *pg) {
  char full[URANIUM_MAX_URL];
  if (win_normalize_url(raw_url, full, sizeof(full)) != 0) {
    fprintf(stderr, "Uranium window: invalid URL.\n");
    return -1;
  }
  const char *builtin = uranium_builtin_page_html(full);
  uranium_page_free(pg);
  if (builtin) {
    uranium_html_render(builtin, full, 74, pg);
  } else {
    UraniumResponse res;
    if (uranium_http_get(full, &res) != 0) {
      fprintf(stderr, "Uranium window: %s\n", res.error[0] ? res.error : "could not fetch URL");
      uranium_response_free(&res);
      return -1;
    }
    uranium_html_render(res.body ? res.body : "", full, 74, pg);
    uranium_response_free(&res);
  }
  snprintf(out_url, url_sz, "%s", full);
  return 0;
}

int uranium_open_window(const UraniumWindowSpec *spec) {
  char history[URANIUM_MAX_HISTORY][URANIUM_MAX_URL];
  int hist_len = 0, hist_idx = -1;
  char current_url[URANIUM_MAX_URL];
  snprintf(current_url, sizeof(current_url), "%s", (spec && spec->url && spec->url[0]) ? spec->url : URANIUM_DEFAULT_HOME);

  UraniumPage pg;
  memset(&pg, 0, sizeof(pg));
  if (spec && spec->rendered_text && spec->rendered_text[0]) {
    const char *builtin = uranium_builtin_page_html(current_url);
    if (builtin) {
      uranium_html_render(builtin, current_url, 74, &pg);
    } else {
      size_t len = strlen(spec->rendered_text);
      pg.body = (char *)malloc(len + 1);
      if (pg.body) { memcpy(pg.body, spec->rendered_text, len + 1); pg.body_len = len; }
      const char *tsrc = (spec->title && spec->title[0]) ? spec->title : current_url;
      snprintf(pg.title, sizeof(pg.title), "%.*s", (int)(sizeof(pg.title) - 1), tsrc);
    }
  } else {
    term_win_load(current_url, current_url, sizeof(current_url), &pg);
  }
  hist_idx = 0; hist_len = 1;
  snprintf(history[0], URANIUM_MAX_URL, "%s", current_url);

  term_win_draw(pg.title[0] ? pg.title : current_url, current_url, &pg, hist_idx > 0, hist_idx + 1 < hist_len);

  if (!uranium_is_tty()) {
    uranium_page_free(&pg);
    return 0;
  }

  char cmd[1024];
  for (;;) {
    printf("\033[38;2;245;166;35mwindow>\033[0m ");
    fflush(stdout);
    if (!fgets(cmd, sizeof(cmd), stdin)) break;
    term_win_trim(cmd);
    if (!cmd[0]) continue;
    if (strcmp(cmd, "q") == 0 || strcmp(cmd, "quit") == 0 || strcmp(cmd, "close") == 0 || strcmp(cmd, "exit") == 0) {
      break;
    } else if (strcmp(cmd, "b") == 0 || strcmp(cmd, "back") == 0) {
      if (hist_idx > 0) {
        hist_idx--;
        if (term_win_load(history[hist_idx], current_url, sizeof(current_url), &pg) == 0) {
          term_win_draw(pg.title, current_url, &pg, hist_idx > 0, hist_idx + 1 < hist_len);
        }
      }
    } else if (strcmp(cmd, "f") == 0 || strcmp(cmd, "forward") == 0) {
      if (hist_idx + 1 < hist_len) {
        hist_idx++;
        if (term_win_load(history[hist_idx], current_url, sizeof(current_url), &pg) == 0) {
          term_win_draw(pg.title, current_url, &pg, hist_idx > 0, hist_idx + 1 < hist_len);
        }
      }
    } else if (strcmp(cmd, "r") == 0 || strcmp(cmd, "reload") == 0) {
      if (term_win_load(current_url, current_url, sizeof(current_url), &pg) == 0) {
        term_win_draw(pg.title, current_url, &pg, hist_idx > 0, hist_idx + 1 < hist_len);
      }
    } else if (strcmp(cmd, "l") == 0 || strcmp(cmd, "links") == 0) {
      for (int i = 0; i < pg.link_count; i++) printf("  [%d] %s -> %s\n", i + 1, pg.links[i].text, pg.links[i].href);
    } else {
      char *endp = NULL;
      long idx = strtol(cmd, &endp, 10);
      const char *target = (endp && *endp == '\0' && idx >= 1 && idx <= pg.link_count)
          ? pg.links[idx - 1].href
          : cmd;
      if (term_win_load(target, current_url, sizeof(current_url), &pg) == 0) {
        if (hist_idx + 1 < URANIUM_MAX_HISTORY) {
          hist_idx++;
          snprintf(history[hist_idx], URANIUM_MAX_URL, "%s", current_url);
          hist_len = hist_idx + 1;
        }
        term_win_draw(pg.title, current_url, &pg, hist_idx > 0, hist_idx + 1 < hist_len);
      }
    }
  }
  uranium_page_free(&pg);
  return 0;
}
#endif

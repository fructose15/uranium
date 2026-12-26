#include "locale.h"
#include "platform.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
#endif

static char g_raw_locale[64] = "C";
static char g_lang[8] = "en";

static int is_neutral_locale(const char *s) {
  if (!s || !s[0]) return 1;
  while (*s == ' ' || *s == '\t') s++;
  if (!*s) return 1;
  if (strcmp(s, "C") == 0 || strcmp(s, "POSIX") == 0) return 1;
  if (strncmp(s, "C.", 2) == 0 || strncmp(s, "POSIX.", 6) == 0) return 1;
  return 0;
}

static void normalize_lang_code(const char *raw, char out[8]) {
  if (!raw || !raw[0] || is_neutral_locale(raw)) {
    strcpy(out, "en");
    return;
  }
  size_t i = 0;
  while (raw[i] && (raw[i] == ' ' || raw[i] == '\t')) i++;
  if (isalpha((unsigned char)raw[i]) && isalpha((unsigned char)raw[i + 1])) {
    out[0] = (char)tolower((unsigned char)raw[i]);
    out[1] = (char)tolower((unsigned char)raw[i + 1]);
    out[2] = '\0';
    return;
  }
  strcpy(out, "en");
}

const char *uranium_detect_system_lang(void) {
#if defined(_WIN32) || defined(_WIN64)
  WCHAR wbuf[LOCALE_NAME_MAX_LENGTH];
  if (GetUserDefaultLocaleName(wbuf, LOCALE_NAME_MAX_LENGTH) > 0) {
    int n = WideCharToMultiByte(CP_UTF8, 0, wbuf, -1, g_raw_locale, (int)sizeof(g_raw_locale) - 1, NULL, NULL);
    if (n > 0) {
      g_raw_locale[sizeof(g_raw_locale) - 1] = '\0';
      normalize_lang_code(g_raw_locale, g_lang);
      return g_lang;
    }
  }
#endif

  const char *env = getenv("LC_ALL");
  if (!env || !env[0]) env = getenv("LC_MESSAGES");
  if (!env || !env[0]) env = getenv("LANGUAGE");
  if (!env || !env[0]) env = getenv("LANG");
  if (env && !is_neutral_locale(env)) {
    snprintf(g_raw_locale, sizeof(g_raw_locale), "%s", env);
    normalize_lang_code(g_raw_locale, g_lang);
    return g_lang;
  }

#if defined(__APPLE__)
  /* macOS / iOS shells often leave LANG=C.UTF-8 even when OS language is Vietnamese/Japanese/etc. */
  CFArrayRef langs = CFLocaleCopyPreferredLanguages();
  if (langs) {
    if (CFArrayGetCount(langs) > 0) {
      CFStringRef first = (CFStringRef)CFArrayGetValueAtIndex(langs, 0);
      if (first && CFStringGetCString(first, g_raw_locale, (CFIndex)sizeof(g_raw_locale), kCFStringEncodingUTF8)) {
        CFRelease(langs);
        normalize_lang_code(g_raw_locale, g_lang);
        return g_lang;
      }
    }
    CFRelease(langs);
  }
#endif

#if defined(__ANDROID__) || defined(URANIUM_PLATFORM_ANDROID)
  FILE *fp = popen("getprop persist.sys.locale 2>/dev/null", "r");
  if (fp) {
    if (fgets(g_raw_locale, (int)sizeof(g_raw_locale), fp)) {
      size_t len = strlen(g_raw_locale);
      while (len > 0 && (g_raw_locale[len - 1] == '\n' || g_raw_locale[len - 1] == '\r')) {
        g_raw_locale[--len] = '\0';
      }
    }
    pclose(fp);
    if (g_raw_locale[0] && !is_neutral_locale(g_raw_locale)) {
      normalize_lang_code(g_raw_locale, g_lang);
      return g_lang;
    }
  }
#endif

#if defined(__linux__) || defined(URANIUM_PLATFORM_LINUX) || defined(URANIUM_PLATFORM_UNIX)
  const char *locale_files[] = {"/etc/locale.conf", "/etc/default/locale", NULL};
  for (int i = 0; locale_files[i]; i++) {
    FILE *fp = fopen(locale_files[i], "r");
    if (!fp) continue;
    char lbuf[128];
    while (fgets(lbuf, (int)sizeof(lbuf), fp)) {
      if (strncmp(lbuf, "LANG=", 5) == 0 || strncmp(lbuf, "LC_ALL=", 7) == 0) {
        char *val = strchr(lbuf, '=');
        if (!val) continue;
        val++;
        if (*val == '"' || *val == '\'') val++;
        size_t vlen = strlen(val);
        while (vlen > 0 && (val[vlen - 1] == '\n' || val[vlen - 1] == '\r' ||
                            val[vlen - 1] == '"' || val[vlen - 1] == '\'')) {
          val[--vlen] = '\0';
        }
        if (val[0] && !is_neutral_locale(val)) {
          snprintf(g_raw_locale, sizeof(g_raw_locale), "%s", val);
          fclose(fp);
          normalize_lang_code(g_raw_locale, g_lang);
          return g_lang;
        }
      }
    }
    fclose(fp);
  }
#endif

  if (env && env[0]) {
    snprintf(g_raw_locale, sizeof(g_raw_locale), "%s", env);
  } else {
    strcpy(g_raw_locale, "en_US.UTF-8");
  }
  strcpy(g_lang, "en");
  return g_lang;
}

void uranium_set_lang(const char *code) {
  if (!code || !code[0] || strcmp(code, "auto") == 0) {
    uranium_detect_system_lang();
    return;
  }
  snprintf(g_raw_locale, sizeof(g_raw_locale), "%s", code);
  normalize_lang_code(code, g_lang);
}

const char *uranium_get_lang(void) { return g_lang; }
const char *uranium_get_raw_locale(void) { return g_raw_locale; }

static const char *const STR_EN[U_STR_COUNT] = {
  "Browse the web straight inside your terminal.",
  "Commands (type a URL, link number, or command):",
  "Type 'window <url>' for an embedded web window, 'help' for commands, or a URL.",
  "Fetching",
  "Loaded",
  "Invalid URL. Use http://, https://, or uranium:// (type 'help' for commands).",
  "Could not fetch URL",
  "No link with that number.",
  "No navigation history in that direction.",
  "Bookmark saved",
  "No bookmarks saved yet.",
  "Page links",
  "System locale",
  "Language switched to",
  "Uranium Build Configuration",
  "No matching lines found.",
  "Exited Uranium."
};

static const char *const STR_VI[U_STR_COUNT] = {
  "Chạy trình duyệt web ngay trên Terminal.",
  "Lệnh (nhập URL, số liên kết, hoặc lệnh):",
  "Gõ 'window <url>' để mở cửa sổ web nhúng, 'help' xem lệnh, hoặc nhập URL.",
  "Đang tải",
  "Đã tải",
  "URL không hợp lệ. Dùng http://, https:// hoặc uranium:// (gõ 'help' để xem lệnh).",
  "Không thể tải URL",
  "Không có liên kết với số đó.",
  "Không còn lịch sử theo hướng đó.",
  "Đã lưu dấu trang",
  "Chưa có dấu trang nào.",
  "Liên kết trên trang",
  "Ngôn ngữ hệ thống",
  "Đã chuyển ngôn ngữ sang",
  "Cấu hình biên dịch Uranium",
  "Không tìm thấy dòng khớp.",
  "Đã thoát Uranium."
};

static const char *const STR_JA[U_STR_COUNT] = {
  "ターミナル内で直接ウェブを閲覧します。",
  "コマンド（URL、リンク番号、またはコマンドを入力）:",
  "'window <url>' で埋め込みウィンドウ、'help' でヘルプ、URL入力で閲覧します。",
  "取得中",
  "読み込み完了",
  "無効なURLです。http://、https://、uranium:// を使用してください。",
  "URLを取得できませんでした",
  "該当するリンク番号がありません。",
  "その方向の履歴はありません。",
  "ブックマークを保存しました",
  "ブックマークはまだありません。",
  "ページ内のリンク",
  "システム言語",
  "言語を切り替えました",
  "Uranium ビルド構成",
  "一致する行が見つかりません。",
  "Uraniumを終了しました。"
};

static const char *const STR_FR[U_STR_COUNT] = {
  "Naviguez sur le web directement dans votre terminal.",
  "Commandes (saisissez une URL, un numéro de lien ou une commande) :",
  "Tapez 'window <url>' pour une fenêtre web, 'help' pour l'aide ou une URL.",
  "Chargement de",
  "Chargé",
  "URL invalide. Utilisez http://, https:// ou uranium://.",
  "Impossible de récupérer l'URL",
  "Aucun lien ne porte ce numéro.",
  "Aucun historique dans cette direction.",
  "Favori enregistré",
  "Aucun favori enregistré.",
  "Liens de la page",
  "Langue système",
  "Langue changée en",
  "Configuration de compilation Uranium",
  "Aucune ligne correspondante.",
  "Uranium fermé."
};

static const char *const STR_ES[U_STR_COUNT] = {
  "Navega por la web directamente en tu terminal.",
  "Comandos (escribe una URL, número de enlace o comando):",
  "Escribe 'window <url>' para ventana web, 'help' para comandos o una URL.",
  "Cargando",
  "Cargado",
  "URL inválida. Usa http://, https:// o uranium://.",
  "No se pudo obtener la URL",
  "No existe un enlace con ese número.",
  "No hay historial en esa dirección.",
  "Marcador guardado",
  "Aún no hay marcadores.",
  "Enlaces de la página",
  "Idioma del sistema",
  "Idioma cambiado a",
  "Configuración de compilación Uranium",
  "No se encontraron líneas coincidentes.",
  "Uranium cerrado."
};

const char *uranium_tr(UraniumStrId id) {
  if (id < 0 || id >= U_STR_COUNT) return "";
  if (strcmp(g_lang, "vi") == 0) return STR_VI[id];
  if (strcmp(g_lang, "ja") == 0) return STR_JA[id];
  if (strcmp(g_lang, "fr") == 0) return STR_FR[id];
  if (strcmp(g_lang, "es") == 0) return STR_ES[id];
  return STR_EN[id];
}

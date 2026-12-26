#ifndef URANIUM_LOCALE_H
#define URANIUM_LOCALE_H

typedef enum {
  U_STR_TAGLINE = 0,
  U_STR_HELP_HEADER,
  U_STR_PROMPT_HINT,
  U_STR_LOADING,
  U_STR_LOADED,
  U_STR_ERR_URL,
  U_STR_ERR_FETCH,
  U_STR_ERR_NO_LINK,
  U_STR_NO_HISTORY,
  U_STR_BOOKMARK_ADDED,
  U_STR_NO_BOOKMARKS,
  U_STR_LINKS_HEADER,
  U_STR_LANG_CURRENT,
  U_STR_LANG_SET,
  U_STR_CONFIG_HEADER,
  U_STR_FIND_NONE,
  U_STR_GOODBYE,
  U_STR_COUNT
} UraniumStrId;

/* Detect the host machine's OS language (never hardcoded to any single language). */
const char *uranium_detect_system_lang(void);

/* Set active language code ("auto" re-detects host machine locale). */
void uranium_set_lang(const char *code);

/* Current resolved 2-letter language code (e.g. "vi", "en", "ja", "fr"). */
const char *uranium_get_lang(void);

/* Raw detected system locale tag (e.g. "vi_VN.UTF-8", "en_US.UTF-8"). */
const char *uranium_get_raw_locale(void);

/* Lookup localized message string. */
const char *uranium_tr(UraniumStrId id);

#endif /* URANIUM_LOCALE_H */

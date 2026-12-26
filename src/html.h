#ifndef URANIUM_HTML_H
#define URANIUM_HTML_H

#include "config.h"
#include <stddef.h>

typedef struct {
  char text[128];
  char href[URANIUM_MAX_URL];
} UraniumLink;

typedef struct {
  char title[256];
  char *body;
  size_t body_len;
  UraniumLink links[URANIUM_MAX_LINKS];
  int link_count;
} UraniumPage;

void uranium_page_free(UraniumPage *page);
int uranium_html_render(const char *html, const char *base_url, int width, UraniumPage *out);

#endif /* URANIUM_HTML_H */

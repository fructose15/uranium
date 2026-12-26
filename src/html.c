#include "html.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  char *buf;
  size_t len;
  size_t cap;
} StrBuf;

static int sb_push(StrBuf *sb, char c) {
  if (sb->len + 2 >= sb->cap) {
    size_t ncap = sb->cap ? sb->cap * 2 : 4096;
    char *nb = (char *)realloc(sb->buf, ncap);
    if (!nb) return -1;
    sb->buf = nb;
    sb->cap = ncap;
  }
  sb->buf[sb->len++] = c;
  sb->buf[sb->len] = '\0';
  return 0;
}

static int sb_append(StrBuf *sb, const char *s) {
  while (s && *s) {
    if (sb_push(sb, *s++) != 0) return -1;
  }
  return 0;
}

static int starts_ci(const char *s, const char *prefix) {
  while (*prefix) {
    if (tolower((unsigned char)*s) != tolower((unsigned char)*prefix)) return 0;
    s++;
    prefix++;
  }
  return 1;
}

static int tag_is(const char *p, const char *name) {
  if (*p != '<') return 0;
  size_t nlen = strlen(name);
  if (!starts_ci(p + 1, name)) return 0;
  char next = p[1 + nlen];
  return next == '>' || next == '/' || isspace((unsigned char)next) || next == '\0';
}

static int encode_utf8(unsigned long cp, char out[5]) {
  if (cp == 0) { out[0] = '\0'; return 0; }
  if (cp < 0x80) {
    out[0] = (char)cp; out[1] = '\0'; return 1;
  } else if (cp < 0x800) {
    out[0] = (char)(0xC0 | (cp >> 6));
    out[1] = (char)(0x80 | (cp & 0x3F));
    out[2] = '\0'; return 2;
  } else if (cp < 0x10000) {
    out[0] = (char)(0xE0 | (cp >> 12));
    out[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
    out[2] = (char)(0x80 | (cp & 0x3F));
    out[3] = '\0'; return 3;
  } else if (cp <= 0x10FFFF) {
    out[0] = (char)(0xF0 | (cp >> 18));
    out[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
    out[2] = (char)(0x80 | ((cp >> 6) & 0x3F));
    out[3] = (char)(0x80 | (cp & 0x3F));
    out[4] = '\0'; return 4;
  }
  out[0] = '?'; out[1] = '\0'; return 1;
}

static void decode_entity(const char *p, size_t *consumed, char out[5]) {
  if (starts_ci(p, "&amp;"))  { *consumed = 5; strcpy(out, "&"); return; }
  if (starts_ci(p, "&lt;"))   { *consumed = 4; strcpy(out, "<"); return; }
  if (starts_ci(p, "&gt;"))   { *consumed = 4; strcpy(out, ">"); return; }
  if (starts_ci(p, "&quot;")) { *consumed = 6; strcpy(out, "\""); return; }
  if (starts_ci(p, "&apos;")) { *consumed = 6; strcpy(out, "'"); return; }
  if (starts_ci(p, "&nbsp;")) { *consumed = 6; strcpy(out, " "); return; }
  if (starts_ci(p, "&copy;")) { *consumed = 6; strcpy(out, "©"); return; }
  if (starts_ci(p, "&mdash;")){ *consumed = 7; strcpy(out, "—"); return; }
  if (starts_ci(p, "&ndash;")){ *consumed = 7; strcpy(out, "–"); return; }
  if (p[1] == '#') {
    char *end = NULL;
    unsigned long cp = 0;
    if (p[2] == 'x' || p[2] == 'X') cp = strtoul(p + 3, &end, 16);
    else cp = strtoul(p + 2, &end, 10);
    if (end && *end == ';' && cp > 0 && (size_t)(end - p) < 12) {
      *consumed = (size_t)(end - p + 1);
      encode_utf8(cp, out);
      return;
    }
  }
  *consumed = 1;
  out[0] = '&';
  out[1] = '\0';
}

static void resolve_url(const char *base, const char *href, char *out, size_t out_sz) {
  if (!href || !href[0]) {
    out[0] = '\0';
    return;
  }
  if (starts_ci(href, "http://") || starts_ci(href, "https://") || starts_ci(href, "uranium://")) {
    snprintf(out, out_sz, "%s", href);
    return;
  }
  if (href[0] == '/' && href[1] == '/') {
    snprintf(out, out_sz, "https:%s", href);
    return;
  }
  if (href[0] == '/' && base && base[0]) {
    const char *scheme = strstr(base, "://");
    if (scheme) {
      const char *slash = strchr(scheme + 3, '/');
      size_t origin_len = slash ? (size_t)(slash - base) : strlen(base);
      if (origin_len + strlen(href) + 1 < out_sz) {
        memcpy(out, base, origin_len);
        strcpy(out + origin_len, href);
        return;
      }
    }
  }
  snprintf(out, out_sz, "%s", href);
}

static void extract_attr(const char *tag, const char *attr, char *out, size_t out_sz) {
  out[0] = '\0';
  const char *p = tag;
  size_t alen = strlen(attr);
  while (*p && *p != '>') {
    if (starts_ci(p, attr) && p[alen] == '=') {
      p += alen + 1;
      char q = (*p == '"' || *p == '\'') ? *p++ : '\0';
      size_t i = 0;
      while (*p && *p != '>' && i + 1 < out_sz) {
        if (q && *p == q) break;
        if (!q && isspace((unsigned char)*p)) break;
        out[i++] = *p++;
      }
      out[i] = '\0';
      return;
    }
    p++;
  }
}

static void trim_buf_inplace(char *s) {
  size_t len = strlen(s);
  while (len > 0 && isspace((unsigned char)s[len - 1])) s[--len] = '\0';
  char *start = s;
  while (*start && isspace((unsigned char)*start)) start++;
  if (start != s) memmove(s, start, strlen(start) + 1);
}

static void flush_pending_bullet(StrBuf *sb, int *pending_bullet, int *col, int *last_space) {
  if (*pending_bullet) {
    if (sb->len > 0 && sb->buf[sb->len - 1] != '\n') sb_push(sb, '\n');
    sb_append(sb, "  - ");
    *col = 4;
    *last_space = 1;
    *pending_bullet = 0;
  }
}

void uranium_page_free(UraniumPage *page) {
  if (page && page->body) {
    free(page->body);
    page->body = NULL;
    page->body_len = 0;
  }
}

int uranium_html_render(const char *html, const char *base_url, int width, UraniumPage *out) {
  memset(out, 0, sizeof(*out));
  if (width < 40) width = 80;

  StrBuf sb = {0};
  int in_script = 0, in_style = 0, in_head = 0, in_noscript = 0;
  int svg_depth = 0, template_depth = 0;
  int in_title = 0, in_link = 0, pending_bullet = 0;
  int col = 0, last_space = 1, need_link_space = 0;
  size_t title_len = 0;
  char current_href[URANIUM_MAX_URL] = {0};
  char link_text[128] = {0};
  size_t link_text_len = 0;

  const char *p = html ? html : "";
  while (*p) {
    /* Skip HTML comments completely */
    if (strncmp(p, "<!--", 4) == 0) {
      const char *end = strstr(p + 4, "-->");
      p = end ? (end + 3) : (p + strlen(p));
      continue;
    }

    if (*p == '<') {
      const char *gt = strchr(p, '>');
      if (!gt) break;

      if (tag_is(p, "title")) { in_title = 1; }
      else if (tag_is(p, "/title")) { in_title = 0; }
      else if (tag_is(p, "script")) { in_script = 1; }
      else if (tag_is(p, "/script")) { in_script = 0; }
      else if (tag_is(p, "style")) { in_style = 1; }
      else if (tag_is(p, "/style")) { in_style = 0; }
      else if (tag_is(p, "head")) { in_head = 1; }
      else if (tag_is(p, "/head")) { in_head = 0; }
      else if (tag_is(p, "noscript")) { in_noscript = 1; }
      else if (tag_is(p, "/noscript")) { in_noscript = 0; }
      else if (tag_is(p, "svg")) { svg_depth++; }
      else if (tag_is(p, "/svg")) { if (svg_depth > 0) svg_depth--; }
      else if (tag_is(p, "template")) { template_depth++; }
      else if (tag_is(p, "/template")) { if (template_depth > 0) template_depth--; }
      else if (!in_script && !in_style && !in_head && !in_noscript && svg_depth == 0 && template_depth == 0) {
        if (tag_is(p, "a")) {
          extract_attr(p, "href", current_href, sizeof(current_href));
          in_link = 1;
          link_text[0] = '\0';
          link_text_len = 0;
        } else if (tag_is(p, "/a") && in_link) {
          in_link = 0;
          if (current_href[0] && out->link_count < URANIUM_MAX_LINKS &&
              !starts_ci(current_href, "javascript:") && !starts_ci(current_href, "#")) {
            trim_buf_inplace(link_text);
            UraniumLink *lnk = &out->links[out->link_count++];
            resolve_url(base_url, current_href, lnk->href, sizeof(lnk->href));
            const char *lsrc = link_text[0] ? link_text : lnk->href;
            snprintf(lnk->text, sizeof(lnk->text), "%.*s", (int)(sizeof(lnk->text) - 1), lsrc);
            flush_pending_bullet(&sb, &pending_bullet, &col, &last_space);
            char tag[24];
            snprintf(tag, sizeof(tag), "[%d]", out->link_count);
            if (!last_space && sb.len > 0 && sb.buf[sb.len - 1] != ' ' && sb.buf[sb.len - 1] != '\n') {
              sb_push(&sb, ' ');
              col++;
            }
            sb_append(&sb, tag);
            col += (int)strlen(tag);
            last_space = 0;
            need_link_space = 1;
          }
          current_href[0] = '\0';
        } else if (tag_is(p, "li")) {
          pending_bullet = 1;
          need_link_space = 0;
        } else if (tag_is(p, "/li")) {
          if (!pending_bullet) {
            if (sb.len > 0 && sb.buf[sb.len - 1] != '\n') sb_push(&sb, '\n');
            col = 0;
            last_space = 1;
          }
          pending_bullet = 0;
          need_link_space = 0;
        } else if (tag_is(p, "br") || tag_is(p, "/p") || tag_is(p, "/div") ||
                   tag_is(p, "/h1") || tag_is(p, "/h2") || tag_is(p, "/h3") ||
                   tag_is(p, "/h4") || tag_is(p, "/tr") || tag_is(p, "/section") ||
                   tag_is(p, "/article") || tag_is(p, "/header") || tag_is(p, "/footer")) {
          if (sb.len > 0 && sb.buf[sb.len - 1] != '\n') sb_push(&sb, '\n');
          if ((tag_is(p, "/p") || tag_is(p, "/h1") || tag_is(p, "/h2")) &&
              sb.len > 1 && !(sb.buf[sb.len - 1] == '\n' && sb.buf[sb.len - 2] == '\n')) {
            sb_push(&sb, '\n');
          }
          col = 0;
          last_space = 1;
          need_link_space = 0;
        } else if (tag_is(p, "h1") || tag_is(p, "h2") || tag_is(p, "h3") || tag_is(p, "h4")) {
          if (sb.len > 0 && sb.buf[sb.len - 1] != '\n') sb_push(&sb, '\n');
          col = 0;
          last_space = 1;
          need_link_space = 0;
        }
      }
      p = gt + 1;
      continue;
    }

    char decoded[5];
    size_t used = 1;
    if (*p == '&') {
      decode_entity(p, &used, decoded);
      p += used;
    } else {
      decoded[0] = *p++;
      decoded[1] = '\0';
    }

    if (in_title) {
      for (const char *d = decoded; *d; d++) {
        if (title_len + 1 < sizeof(out->title) && *d != '\n' && *d != '\r') {
          out->title[title_len++] = *d;
          out->title[title_len] = '\0';
        }
      }
      continue;
    }

    if (in_script || in_style || in_head || in_noscript || svg_depth > 0 || template_depth > 0) {
      continue;
    }

    for (const char *d = decoded; *d; d++) {
      char c = *d;
      if (c == '\r' || c == '\n' || c == '\t' || c == ' ') {
        if (!last_space && !pending_bullet) {
          if (col >= width - 2) {
            sb_push(&sb, '\n');
            col = 0;
          } else {
            sb_push(&sb, ' ');
            col++;
          }
          last_space = 1;
          need_link_space = 0;
          if (in_link && link_text_len + 1 < sizeof(link_text)) {
            link_text[link_text_len++] = ' ';
            link_text[link_text_len] = '\0';
          }
        }
        continue;
      }

      flush_pending_bullet(&sb, &pending_bullet, &col, &last_space);
      if (need_link_space && c != ',' && c != '.' && c != ';' && c != ':' && c != ')' && c != ']') {
        if (col >= width - 2) {
          sb_push(&sb, '\n');
          col = 0;
        } else {
          sb_push(&sb, ' ');
          col++;
        }
      }
      need_link_space = 0;
      last_space = 0;
      sb_push(&sb, c);
      col++;
      if (in_link && link_text_len + 1 < sizeof(link_text)) {
        link_text[link_text_len++] = c;
        link_text[link_text_len] = '\0';
      }
    }
  }

  trim_buf_inplace(out->title);
  if (!sb.buf) {
    sb.buf = (char *)malloc(1);
    if (sb.buf) sb.buf[0] = '\0';
  }
  out->body = sb.buf;
  out->body_len = sb.len;
  return 0;
}

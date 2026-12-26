#ifndef URANIUM_NET_H
#define URANIUM_NET_H

#include <stddef.h>

typedef struct {
  int status_code;
  char *body;
  size_t len;
  char error[256];
} UraniumResponse;

void uranium_response_free(UraniumResponse *res);
int uranium_http_get(const char *url, UraniumResponse *out);

#endif /* URANIUM_NET_H */

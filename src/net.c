#include "net.h"
#include "platform.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void uranium_response_free(UraniumResponse *res) {
  if (res && res->body) {
    free(res->body);
    res->body = NULL;
    res->len = 0;
  }
}

#if defined(URANIUM_USE_WINHTTP) && (defined(_WIN32) || defined(_WIN64))
/* Native Windows HTTPS/HTTP via WinHTTP (configured through config.h) */
#include <winhttp.h>

int uranium_http_get(const char *url, UraniumResponse *out) {
  memset(out, 0, sizeof(*out));
  WCHAR wurl[URANIUM_MAX_URL];
  MultiByteToWideChar(CP_UTF8, 0, url, -1, wurl, URANIUM_MAX_URL);

  URL_COMPONENTS uc;
  WCHAR host[256] = {0}, path[1024] = {0};
  memset(&uc, 0, sizeof(uc));
  uc.dwStructSize = sizeof(uc);
  uc.lpszHostName = host; uc.dwHostNameLength = 256;
  uc.lpszUrlPath = path;  uc.dwUrlPathLength = 1024;
  if (!WinHttpCrackUrl(wurl, 0, 0, &uc)) {
    strcpy(out->error, "WinHttpCrackUrl failed");
    return -1;
  }

  HINTERNET hSession = WinHttpOpen(L"Uranium", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                   WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
  if (!hSession) { strcpy(out->error, "WinHttpOpen failed"); return -1; }

  HINTERNET hConnect = WinHttpConnect(hSession, host, uc.nPort, 0);
  if (!hConnect) {
    WinHttpCloseHandle(hSession);
    strcpy(out->error, "WinHttpConnect failed");
    return -1;
  }

  DWORD flags = (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
  HINTERNET hReq = WinHttpOpenRequest(hConnect, L"GET", path[0] ? path : L"/",
                                      NULL, WINHTTP_NO_REFERER,
                                      WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
  if (!hReq || !WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0, NULL, 0, 0, 0) ||
      !WinHttpReceiveResponse(hReq, NULL)) {
    if (hReq) WinHttpCloseHandle(hReq);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
    strcpy(out->error, "WinHTTP request failed");
    return -1;
  }

  DWORD status = 0, ssz = sizeof(status);
  WinHttpQueryHeaders(hReq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                      WINHTTP_HEADER_NAME_BY_INDEX, &status, &ssz, WINHTTP_NO_HEADER_INDEX);
  out->status_code = (int)status;

  size_t cap = 8192;
  out->body = (char *)malloc(cap);
  out->body[0] = '\0';
  DWORD avail = 0;
  while (WinHttpQueryDataAvailable(hReq, &avail) && avail > 0 && out->len < URANIUM_MAX_BODY) {
    if (out->len + avail + 1 > cap) {
      cap = (out->len + avail + 1) * 2;
      out->body = (char *)realloc(out->body, cap);
    }
    DWORD read = 0;
    if (!WinHttpReadData(hReq, out->body + out->len, avail, &read)) break;
    out->len += read;
    out->body[out->len] = '\0';
  }

  WinHttpCloseHandle(hReq);
  WinHttpCloseHandle(hConnect);
  WinHttpCloseHandle(hSession);
  return 0;
}

#elif defined(URANIUM_USE_CURL)
/* POSIX build with libcurl (enabled by ./configure when libcurl is available) */
#include <curl/curl.h>

static size_t write_cb(void *ptr, size_t size, size_t nmemb, void *userdata) {
  UraniumResponse *res = (UraniumResponse *)userdata;
  size_t bytes = size * nmemb;
  if (res->len + bytes >= URANIUM_MAX_BODY) return 0;
  char *nb = (char *)realloc(res->body, res->len + bytes + 1);
  if (!nb) return 0;
  res->body = nb;
  memcpy(res->body + res->len, ptr, bytes);
  res->len += bytes;
  res->body[res->len] = '\0';
  return bytes;
}

int uranium_http_get(const char *url, UraniumResponse *out) {
  memset(out, 0, sizeof(*out));
  CURL *curl = curl_easy_init();
  if (!curl) { strcpy(out->error, "curl_easy_init failed"); return -1; }
  curl_easy_setopt(curl, CURLOPT_URL, url);
  curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
  curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 5L);
  curl_easy_setopt(curl, CURLOPT_TIMEOUT, 12L);
  curl_easy_setopt(curl, CURLOPT_USERAGENT, URANIUM_USER_AGENT);
  curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
  curl_easy_setopt(curl, CURLOPT_WRITEDATA, out);

  CURLcode rc = curl_easy_perform(curl);
  long code = 0;
  curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &code);
  out->status_code = (int)code;
  curl_easy_cleanup(curl);

  if (rc != CURLE_OK) {
    snprintf(out->error, sizeof(out->error), "%s", curl_easy_strerror(rc));
    return -1;
  }
  return 0;
}

#else
/* Zero-dependency POSIX socket HTTP/1.1 fallback when libcurl is not installed */
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>

int uranium_http_get(const char *url, UraniumResponse *out) {
  memset(out, 0, sizeof(*out));
  if (strncmp(url, "https://", 8) == 0) {
    strcpy(out->error, "HTTPS requires libcurl or OpenSSL (re-run ./configure --with-curl=yes)");
    return -1;
  }
  if (strncmp(url, "http://", 7) != 0) {
    strcpy(out->error, "Unsupported URL scheme");
    return -1;
  }
  const char *p = url + 7;
  char host[256] = {0}, port[16] = "80";
  const char *slash = strchr(p, '/');
  size_t hlen = slash ? (size_t)(slash - p) : strlen(p);
  if (hlen >= sizeof(host)) { strcpy(out->error, "Host too long"); return -1; }
  memcpy(host, p, hlen);
  host[hlen] = '\0';

  char *colon = strchr(host, ':');
  if (colon) {
    *colon = '\0';
    strncpy(port, colon + 1, sizeof(port) - 1);
  }
  const char *path = slash ? slash : "/";

  struct addrinfo hints, *res = NULL;
  memset(&hints, 0, sizeof(hints));
  hints.ai_family = AF_UNSPEC;
  hints.ai_socktype = SOCK_STREAM;
  if (getaddrinfo(host, port, &hints, &res) != 0) {
    strcpy(out->error, "DNS resolution failed");
    return -1;
  }
  int fd = -1;
  for (struct addrinfo *it = res; it; it = it->ai_next) {
    fd = socket(it->ai_family, it->ai_socktype, it->ai_protocol);
    if (fd >= 0 && connect(fd, it->ai_addr, it->ai_addrlen) == 0) break;
    if (fd >= 0) { close(fd); fd = -1; }
  }
  freeaddrinfo(res);
  if (fd < 0) { strcpy(out->error, "Connection failed"); return -1; }

  char req[1536];
  int rlen = snprintf(req, sizeof(req),
                      "GET %s HTTP/1.0\r\nHost: %s\r\nUser-Agent: %s\r\nConnection: close\r\n\r\n",
                      path, host, URANIUM_USER_AGENT);
  if (send(fd, req, (size_t)rlen, 0) < 0) {
    close(fd);
    strcpy(out->error, "Send failed");
    return -1;
  }

  size_t cap = 8192;
  char *raw = (char *)malloc(cap);
  size_t total = 0;
  ssize_t n;
  while ((n = recv(fd, raw + total, cap - total - 1, 0)) > 0 && total < URANIUM_MAX_BODY) {
    total += (size_t)n;
    if (cap - total < 1024) {
      cap *= 2;
      raw = (char *)realloc(raw, cap);
    }
  }
  close(fd);
  raw[total] = '\0';

  out->status_code = 200;
  sscanf(raw, "HTTP/%*s %d", &out->status_code);
  char *hdr_end = strstr(raw, "\r\n\r\n");
  if (hdr_end) {
    out->body = strdup(hdr_end + 4);
    out->len = strlen(out->body);
    free(raw);
  } else {
    out->body = raw;
    out->len = total;
  }
  return 0;
}
#endif

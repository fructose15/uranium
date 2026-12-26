/*
 * logo.h — Terminal ANSI rendering of the Uranium amber crystal logo.
 * Mirrors the polygonal mineral crystal emblem in assets/logo.png.
 */

#ifndef URANIUM_LOGO_H
#define URANIUM_LOGO_H

#include <stdio.h>

static inline void uranium_print_logo(int use_color) {
  const char *amber = use_color ? "\033[38;2;245;166;35m" : "";
  const char *gold  = use_color ? "\033[38;2;251;191;36m" : "";
  const char *dim   = use_color ? "\033[38;2;148;163;184m" : "";
  const char *reset = use_color ? "\033[0m" : "";
  const char *bold  = use_color ? "\033[1m" : "";

  printf("\n");
  printf("  %s  ▄▄██████▄▄    ▄▄   ▄▄%s\n", gold, reset);
  printf("  %s▄████████████▄    ▀%s     %s%sURANIUM%s  %sTerminal Browser%s\n", amber, reset, bold, gold, reset, dim, reset);
  printf("  %s███▀  ███  ████▄▄%s       %sassets/logo.png · CLI%s\n", gold, reset, dim, reset);
  printf("  %s▀███▄▄███████  ▀██▄%s\n", amber, reset);
  printf("  %s  ▀▀███  ████████▀%s\n", amber, reset);
  printf("  %s ▄▀   ▀▀██████▀▀%s\n", gold, reset);
  printf("\n");
}

#endif /* URANIUM_LOGO_H */

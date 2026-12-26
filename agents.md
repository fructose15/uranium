# agents.md — Uranium CLI

Engineering guide for human contributors and automated coding agents working on the Uranium repository.

## Project Purpose
Uranium is a portable C99 terminal web browser supporting **Unix, Linux, macOS, Android, iOS, and Windows**.
It renders web pages directly inside the terminal and provides an optional **embedded native web window** (`--window` / `window`) without ever invoking an external browser binary (`xdg-open`, `open`, `start`, `ShellExecute`).

## Repository Layout
```
uranium-cli/
├── configure          POSIX sh build configurator -> generates Makefile
├── Makefile           Generated Makefile (Linux/macOS/Unix/Android/iOS)
├── config.h           Windows configuration, WinHTTP, window & command registry
├── Makefile.win       MSVC NMake build file (reads config.h)
├── build.bat          Windows build script (MSVC cl or MinGW-w64 gcc)
├── LICENSE            MIT License
├── MANUAL.md          End-user manual
├── README.md          Quick-start overview
├── agents.md          This file
├── man/
│   └── uranium.1      UNIX troff manual page (section 1)
├── assets/
│   └── logo.png       Official Uranium mineral crystal logo
└── src/
    ├── main.c         CLI entry point, flags, and interactive REPL
    ├── platform.h     Cross-platform OS, TTY, and VT100 helpers
    ├── locale.h/.c    Host OS locale detection and string tables
    ├── html.h/.c      Zero-dependency HTML-to-terminal renderer
    ├── net.h/.c       HTTP/HTTPS client (WinHTTP / libcurl / POSIX sockets)
    ├── window.h/.c    Embedded native web window (never opens external browser)
    └── logo.h         ANSI crystal emblem renderer
```

## Non-Negotiable Rules
1. **System locale first (all OSes)**: Never hardcode UI strings to English or to an AI prompt language. Read the host OS locale on every platform (Linux/Unix `/etc/locale.conf`, macOS/iOS `CFLocaleCopyPreferredLanguages`, Android `getprop persist.sys.locale`, Windows `GetUserDefaultLocaleName`).
2. **Equal OS parity (no platform favoritism)**: Every browser-window feature (toolbar, URL bar, Back/Forward/Reload, history, link handling, clean close, shortcuts, error handling) must be implemented across **all** supported OSes — Linux, Unix/BSD, macOS, Windows, Android, and iOS.
3. **No fake official release version**: Uranium is rolling source (`URANIUM_VERSION "dev"`, no `1.0.0`/`1.1.0` tags).
4. **Dual build parity**:
   - Keep `configure` strictly POSIX `sh` (no bashisms, no GNU-only flags) so it runs on Linux, macOS, FreeBSD/OpenBSD, Android Termux, and iOS iSH.
   - Keep `config.h` self-contained for Windows (`_WIN32` / MSVC / MinGW-w64) with the shared `URANIUM_COMMAND_TABLE(X)` macro registry.
5. **Never open an external browser**:
   - Do not call `system("open ...")`, `system("xdg-open ...")`, `ShellExecute`, or `window.open()` for browsing or window mode.
   - Window mode must spawn Uranium's own embedded window surface (`src/window.c`, `src/window_macos.m`, `src/window_ios.m` on native builds, `WebWindow` component in the web studio).
6. **C99 portability & safety**:
   - Compile cleanly under `gcc -std=c99 -Wall -Wextra -Wpedantic` on POSIX and `/W3` on MSVC.
   - Prefer bounded string copies (`snprintf`) and check allocation return values.
   - Strip `<head>`/`<script>`/`<style>`/`<noscript>`/`<svg>`/`<template>` and HTML comments before terminal rendering.
7. **Documentation sync**:
   - Whenever adding a CLI flag or REPL command, update all four places together:
     1. `URANIUM_COMMAND_TABLE` in `config.h`
     2. Command dispatch in `src/main.c`
     3. `MANUAL.md`
     4. `man/uranium.1`

## Build & Verify
```sh
./configure
make
./uranium --version
./uranium --lang
./uranium --dump uranium://home
```
If updating `man/uranium.1`, verify readability with `man ./man/uranium.1` (when `man` is installed).

# Uranium User Manual

Uranium is a cross-platform CLI web browser that renders pages directly inside your terminal—and can also spawn its own embedded native web window without opening an external browser.

## 1. Installation

### Unix / Linux / macOS / Android / iOS (`configure` → `Makefile`)
```sh
chmod +x configure
./configure
make
sudo make install
```

Useful flags:
- `--target=auto|linux|macos|unix|android|ios` — Select platform explicitly.
- `--prefix=/path` — Custom install location (default `/usr/local`; Termux uses `$PREFIX`).
- `--with-curl=auto|yes|no` — Enable or disable `libcurl` HTTP/HTTPS backend.
- `--with-tls=auto|yes|no` — Enable or disable TLS backend.
- `--with-ncurses=auto|yes|no` — Enable or disable `ncurses` screen handling.
- `--with-webview=auto|yes|no` — Enable embedded native web window backend (`webkit2gtk-4.1` on Linux/Unix, `WKWebView` on macOS/iOS, WebView host on Android).
- `--lang=auto|<code>` — Default fallback locale (`auto` reads the host OS locale).
- `--debug` — Compile with `-g -O0` debug symbols.

### Windows (`config.h`)
Windows builds read `config.h` directly without running POSIX `configure`:
```bat
build.bat
```
Or with Visual Studio NMake:
```bat
nmake -f Makefile.win
```

Install the UNIX manual page on POSIX systems:
```sh
man uranium
```
(Installed to `$(PREFIX)/share/man/man1/uranium.1` by `make install`.)

## 2. Launching Uranium

```sh
uranium                         # Open uranium://home in terminal
uranium https://example.com     # Browse URL directly in terminal text mode
uranium window https://youtube.com   # Open Uranium's embedded web window (no external browser)
uranium --window                # Same as 'uranium window'
uranium --dump uranium://home   # Print rendered text to stdout and exit
uranium lang                    # Print detected machine OS locale (macOS falls back to AppleLanguages)
uranium logo                    # Render Uranium crystal emblem in terminal
uranium version                 # Print version, OS, and window backend
uranium help                    # Print quick CLI usage
```

## 3. Interactive Terminal Commands

| Command | Alias | Description |
| :--- | :--- | :--- |
| `open <url>` | `go`, `o` | Open `http://`, `https://`, or `uranium://` inside terminal |
| `window [url]` | `win`, `w` | Spawn Uranium's own embedded web window (never launches external browser) |
| `links` | `ls`, `l` | List all numbered links on the active page |
| `<n>` / `follow <n>` | `click` | Navigate to link `[n]` |
| `back` / `forward` | `b`, `f` | Navigate session history |
| `reload` | `r` | Refresh active page |
| `find <text>` | `/` | Search lines on active page |
| `bookmark` / `bookmarks` | `bm`, `bms` | Save or view bookmarks |
| `history` | `hist`, `h` | Print navigation history |
| `lang [code\|auto]` | `locale` | Show or switch interface language (`auto` = OS locale) |
| `config` | `info` | Show detected platform, compiler backend, locale, and window support |
| `logo` | — | Display Uranium crystal logo |
| `clear` | `cls`, `c` | Clear terminal screen |
| `help` | `?` | List commands |
| `quit` | `exit`, `q` | Exit Uranium |

## 4. Built-in Offline Pages
- `uranium://home` — Welcome page and quick links
- `uranium://docs` — Command reference
- `uranium://platforms` — Cross-platform build matrix
- `uranium://manual` — Full user manual
- `uranium://man` — `uranium.1` manual page preview
- `uranium://license` — MIT license text
- `uranium://agents` — Contributor and agent guidelines
- `uranium://config` — Active build and system locale details

## 5. System Locale Detection (All Platforms)
Uranium reads the host machine's language automatically:
- Linux / Unix / BSD: `LC_ALL` → `LC_MESSAGES` → `LANGUAGE` → `LANG` → `/etc/locale.conf` / `/etc/default/locale`
- macOS / iOS: env vars above → `CFLocaleCopyPreferredLanguages()` (even when shell uses `C.UTF-8`)
- Android (Termux): env vars above → `getprop persist.sys.locale`
- Windows: `GetUserDefaultLocaleName()`

## 6. Embedded Web Window (`--window` / `window`) — All Platforms
Uranium creates its own window host rather than launching Chrome, Safari, Firefox, or Edge, with toolbar (Back/Forward/Reload/URL bar/Open), history, and link handling across every OS:
- **Linux / Unix / BSD**: `GTK 3` + `WebKitGTK 4.1/4.0` (`./configure --with-webview=yes`), scrollable `X11` (`--with-x11=yes`), or interactive framed terminal window loop
- **Windows (`config.h`)**: Native Win32 window with toolbar, Enter-to-navigate, history stack, WinHTTP TLS 1.2/1.3, HTML rendering, link jump, and keyboard shortcuts (`Ctrl+L`, `Ctrl+R`, `Alt+Left/Right`)
- **macOS**: `Cocoa` `NSWindow` + `WKWebView` (`src/window_macos.m`)
- **iOS**: `UIKit` `UIWindow` + `WKWebView` with toolbar & safe-area layout (`src/window_ios.m`)
- **Android / Termux / SSH / Headless**: Interactive framed browser window loop directly in Terminal

## 7. Release Status & License
Uranium is distributed as rolling source code (**no official version number**).
Released under the MIT License. See `LICENSE`.

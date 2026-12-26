# Uranium CLI

```
    ▄▄██████▄▄    ▄▄   ▄▄
  ▄████████████▄    ▀     
  ███▀  ███  ████▄▄       
  ▀███▄▄███████  ▀██▄
    ▀▀███  ████████▀
   ▄▀   ▀▀██████▀▀
```

Cross-platform terminal web browser written in portable C99 (no official release version — rolling source build).
Browse websites directly inside your terminal **or** open Uranium's own embedded browser window across **Linux, Unix/BSD, macOS, Windows, Android, and iOS** without launching an external browser.

- **Logo**: `assets/logo.png` (and ANSI crystal rendering via `uranium logo`)
- **System locale (all OSes)**: Automatically detects your host machine's OS language:
  - **Linux / Unix / BSD**: `LC_ALL` → `LC_MESSAGES` → `LANGUAGE` → `LANG` → `/etc/locale.conf` / `/etc/default/locale`
  - **macOS / iOS**: Env vars above → `CFLocaleCopyPreferredLanguages()` (even when shell sets `C.UTF-8`)
  - **Android (Termux)**: Env vars above → `getprop persist.sys.locale`
  - **Windows**: `GetUserDefaultLocaleName()`
- **Embedded window parity (all OSes)**: Toolbar (Back/Forward/Reload/editable URL bar/Open), history navigation, link handling, clean close, and zero external browser calls:
  - **Linux / Unix / BSD**: GTK3 + WebKitGTK (`webkit2gtk-4.1` / `4.0`), scrollable X11 window, or interactive framed terminal window
  - **Windows (`config.h`)**: Native Win32 window with toolbar, Enter-to-navigate, session history, WinHTTP TLS 1.2/1.3, HTML rendering, link jump, shortcuts (`Ctrl+L`, `Ctrl+R`, `Alt+Left/Right`)
  - **macOS**: Cocoa `NSWindow` + `WKWebView` (`src/window_macos.m`)
  - **iOS**: UIKit `UIWindow` + `WKWebView` with toolbar & safe-area layout (`src/window_ios.m`)
  - **Android / Termux / SSH / Headless**: Interactive framed browser window loop directly inside the terminal (URL/domain input, link `#`, `b`/`f`/`r`/`l`/`q`)
- **POSIX build (`configure` → `Makefile`)**: Unix, Linux, macOS, Android (Termux / NDK), iOS (iSH / Xcode SDK).
- **Windows build (`config.h`)**: `build.bat` or `nmake -f Makefile.win`.

## Build Instructions

### Linux / Unix / BSD
```sh
chmod +x configure
./configure
make
sudo make install
```

### macOS
```sh
chmod +x configure
./configure --target=macos
make
sudo make install
```

### Android (Termux or NDK)
```sh
chmod +x configure
./configure --target=android
make
make install
```

### iOS (Xcode SDK or iSH)
```sh
chmod +x configure
./configure --target=ios
make
```

### Windows (MSVC / MinGW-w64 using `config.h`)
```bat
build.bat
```
or with Visual Studio NMake:
```bat
nmake -f Makefile.win
```

## Usage (identical on every OS)
```sh
uranium
uranium window https://example.com     # Open Uranium's embedded web window
uranium --window https://example.com
uranium https://example.com            # Browse in terminal text mode
uranium --dump uranium://platforms
uranium lang
uranium logo
uranium help
```

@echo off
setlocal
REM Uranium CLI build script for Windows (reads config.h automatically)

where cl >nul 2>nul
if %ERRORLEVEL% EQU 0 (
  echo Building Uranium with MSVC using config.h...
  cl /nologo /O2 /W3 /utf-8 /I. /Isrc /DURANIUM_PLATFORM_WINDOWS=1 src\main.c src\locale.c src\html.c src\net.c src\window.c /Fe:uranium.exe /link winhttp.lib ws2_32.lib user32.lib gdi32.lib
  if %ERRORLEVEL% NEQ 0 exit /b %ERRORLEVEL%
  echo Built uranium.exe successfully.
  exit /b 0
)

where gcc >nul 2>nul
if %ERRORLEVEL% EQU 0 (
  echo Building Uranium with MinGW-w64 using config.h...
  gcc -std=c99 -O2 -Wall -I. -Isrc -DURANIUM_PLATFORM_WINDOWS=1 src/main.c src/locale.c src/html.c src/net.c src/window.c -o uranium.exe -lwinhttp -lws2_32 -luser32 -lgdi32 -lm
  if %ERRORLEVEL% NEQ 0 exit /b %ERRORLEVEL%
  echo Built uranium.exe successfully.
  exit /b 0
)

echo Error: No C compiler found. Install Visual Studio Build Tools or MinGW-w64.
exit /b 1

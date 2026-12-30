@echo off
setlocal
set "ROOT=%~dp0"
set "EXPECT="
set "ARCH=%PROCESSOR_ARCHITECTURE%"
if defined PROCESSOR_ARCHITEW6432 set "ARCH=%PROCESSOR_ARCHITEW6432%"
rem MSYS2 selects the native toolchain even when cmd.exe runs under emulation.
if /I "%MSYSTEM%"=="CLANGARM64" set "ARCH=ARM64"
if /I "%MSYSTEM%"=="UCRT64" set "ARCH=AMD64"
if /I "%MSYSTEM%"=="MINGW64" set "ARCH=AMD64"
if /I "%MSYSTEM%"=="CLANG64" set "ARCH=AMD64"
if /I "%ARCH%"=="AMD64" set "EXPECT=windows-x86_64"
if /I "%ARCH%"=="ARM64" set "EXPECT=windows-arm64"
if not defined EXPECT (
  echo Unsupported Windows architecture. Use a native x64 or ARM64 terminal. 1>&2
  exit /b 1
)
if not defined CC (
  if /I "%EXPECT%"=="windows-arm64" (set "CC=clang") else (set "CC=gcc")
)
if not defined CXX (
  if /I "%EXPECT%"=="windows-arm64" (set "CXX=clang++") else (set "CXX=g++")
)
where "%CC%" >nul 2>nul || (echo Install the matching MinGW-w64 or LLVM MinGW toolchain and add it to PATH. 1>&2 & exit /b 1)
where "%CXX%" >nul 2>nul || (echo C++17 compiler missing from PATH. 1>&2 & exit /b 1)
if not exist "%ROOT%bin" mkdir "%ROOT%bin" || exit /b 1
set "TEMPBIN=%ROOT%bin\.bootstrap-%RANDOM%-%RANDOM%"
mkdir "%TEMPBIN%" || exit /b 1
for %%u in (av_runtime av_std av_json av_http) do (
  "%CC%" -std=c11 -O2 -D_WIN32_WINNT=0x0602 -I "%ROOT%runtime" -c "%ROOT%runtime\%%u.c" -o "%TEMPBIN%\%%u.o"
  if errorlevel 1 goto failed
)
"%CXX%" -std=c++17 -O2 -DNOMINMAX -D_WIN32_WINNT=0x0602 "%ROOT%native\main.cpp" "%TEMPBIN%\av_runtime.o" "%TEMPBIN%\av_std.o" "%TEMPBIN%\av_json.o" "%TEMPBIN%\av_http.o" -lm -lws2_32 -o "%TEMPBIN%\aevc.exe"
if errorlevel 1 goto failed
set "ACTUAL="
for /f "delims=" %%h in ('""%TEMPBIN%\aevc.exe" --host"') do set "ACTUAL=%%h"
if not "%ACTUAL%"=="%EXPECT%" (
  echo Compiler target %ACTUAL% does not match %EXPECT%. 1>&2
  goto failed
)
move /Y "%TEMPBIN%\aevc.exe" "%ROOT%bin\aevc.exe" >nul
if errorlevel 1 goto failed
rmdir /S /Q "%TEMPBIN%"
"%ROOT%bin\aevc.exe" --version || exit /b 1
echo Native compiler installed: "%ROOT%bin\aevc.exe"
exit /b 0
:failed
rmdir /S /Q "%TEMPBIN%"
exit /b 1

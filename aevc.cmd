@echo off
setlocal
set "EXE=%~dp0bin\aevc.exe"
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
set "ACTUAL="
if exist "%EXE%" for /f "delims=" %%h in ('""%EXE%" --host" 2^>nul') do set "ACTUAL=%%h"
if not defined ACTUAL goto bootstrap
if not "%ACTUAL%"=="%EXPECT%" goto bootstrap
"%EXE%" --version 2>nul | findstr /X /L /C:"1.0.0 (native C++ frontend; performance revision 2)" >nul
if errorlevel 1 goto bootstrap
goto run
:bootstrap
call "%~dp0install.cmd" 1>&2
if errorlevel 1 exit /b 1
:run
"%EXE%" %*
exit /b %errorlevel%

@echo off
setlocal
cd /d "%~dp0"
set "SMOKE=%TEMP%\aevrix-smoke-%RANDOM%-%RANDOM%"
mkdir "%SMOKE%" || exit /b 1
call aevc.cmd --version || goto failed
call aevc.cmd check examples\project\main.aev || goto failed
call aevc.cmd build examples\hello.aev -o "%SMOKE%\hello.exe" || goto failed
"%SMOKE%\hello.exe" > "%SMOKE%\hello.txt" || goto failed
call aevc.cmd build examples\array_pipeline.aev --kernels examples\maps.aev --threads 4 -o "%SMOKE%\pipeline.exe" || goto failed
"%SMOKE%\pipeline.exe" > "%SMOKE%\pipeline.txt" || goto failed
call aevc.cmd build examples\prepared.aev -o "%SMOKE%\prepared.exe" || goto failed
"%SMOKE%\prepared.exe" > "%SMOKE%\prepared.txt" || goto failed
powershell -NoProfile -NonInteractive -Command "$d=$env:SMOKE; if (([IO.File]::ReadAllText((Join-Path $d 'hello.txt'))) -ne ('Factorial: 3628800'+[char]10+'16'+[char]10) -or ([IO.File]::ReadAllText((Join-Path $d 'pipeline.txt'))) -ne ('21'+[char]10+'12'+[char]10) -or ([IO.File]::ReadAllText((Join-Path $d 'prepared.txt'))) -ne ('999'+[char]10+'item-999'+[char]10+'1.5'+[char]10+'true'+[char]10)) { exit 1 }" || goto failed
rmdir /S /Q "%SMOKE%"
echo Native smoke checks passed.
exit /b 0
:failed
rmdir /S /Q "%SMOKE%"
echo Native smoke checks failed. 1>&2
exit /b 1

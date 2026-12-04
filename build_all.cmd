@echo off
rem Sulekhanee Native Keyboard - build everything: DLLs, tests, settings, installer.
rem Double-click or run from a command prompt. The full log is build\build_all.log.
setlocal
cd /d "%~dp0"
if not exist build mkdir build
set "LOG=build\build_all.log"
echo ===== Sulekhanee build %DATE% %TIME% ===== > "%LOG%"

echo [1/2] Keyboards, tests, settings program...
call build.cmd >> "%LOG%" 2>&1
if errorlevel 1 goto failed
echo       OK

echo [2/2] Installer...
call build_installer.cmd >> "%LOG%" 2>&1
if errorlevel 1 goto failed
echo       OK

echo.
echo Done. Installer in %~dp0output :
dir /b output\SulekhaneeNativeKeyboard-Setup-*.exe
echo.
echo Right-click the installer and choose "Run as administrator".
echo Log: %LOG%
goto end

:failed
echo.
echo FAILED. Last lines of %LOG%:
echo ------------------------------------------------------------
powershell -NoProfile -Command "Get-Content '%LOG%' -Tail 25"
echo ------------------------------------------------------------
pause
exit /b 1

:end
pause
exit /b 0

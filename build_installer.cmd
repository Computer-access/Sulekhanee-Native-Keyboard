@echo off
rem Sulekhanee Native Keyboard - build the universal installer.
rem Run build.cmd first (DLLs, settings program and editor in build\).
rem Output: output\SulekhaneeNativeKeyboard-Setup-<version>.exe
setlocal
cd /d "%~dp0"
set "NSIS=%ProgramFiles(x86)%\NSIS\makensis.exe"
rem Note: never echo %NSIS% inside ( ) - the ")" in "(x86)" ends the block.
if not exist "%NSIS%" set "NSIS=makensis.exe"
where "%NSIS%" >nul 2>nul || if not exist "%NSIS%" goto no_nsis
if not exist build\SulekhaneeSettings.exe goto no_build
if not exist build\SulekhaneeEditor.exe goto no_build
if not exist build\SULEKHANEE_KN64.dll goto no_build
if not exist build\kbd\x64\kbdsulkn.dll goto no_build
if not exist output mkdir output
cd installer
"%NSIS%" /V2 /INPUTCHARSET UTF8 sulekhanee.nsi || exit /b 1
cd ..
echo == Done: installer is in the output folder
dir /b output\SulekhaneeNativeKeyboard-Setup-*.exe
exit /b 0

:no_nsis
echo NSIS (makensis.exe) not found. Install NSIS 3 from https://nsis.sourceforge.io
exit /b 1

:no_build
echo build\ has no DLLs or settings program - run build.cmd first.
exit /b 1

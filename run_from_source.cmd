@echo off
rem Sulekhanee Editor - build it from the source and start it, to test it quickly.
rem
rem   run_from_source.cmd               build, run the editor's tests, start the editor
rem   run_from_source.cmd file.txt      the same, and open file.txt
rem   run_from_source.cmd --no-tests    build and start without the tests
rem
rem Needs: MSYS2 (C:\msys64, or set MSYS2=...) with the 64-bit g++, and Python 3 (the
rem same as build.cmd; see docs\BUILD.md). Installs nothing: the editor runs from
rem build\SulekhaneeEditor.exe and keeps its settings in %APPDATA%\Sulekhanee\Editor.
rem (The build check on GitHub sets SULEKHANEE_NO_START=1: build only, no pause.)
setlocal
cd /d "%~dp0"
if "%MSYS2%"=="" set "MSYS2=C:\msys64"
set "GXX64=%MSYS2%\mingw64\bin\g++.exe"
if not exist "%GXX64%" (
    echo The 64-bit g++ of MSYS2 was not found at %GXX64%.
    echo Install MSYS2, then in its shell: pacman -S mingw-w64-x86_64-gcc
    echo or set MSYS2 to your MSYS2 folder. See docs\BUILD.md.
    pause
    exit /b 1
)
where python >nul 2>nul || (
    echo Python 3 was not found on PATH. See docs\BUILD.md.
    pause
    exit /b 1
)
set "PATH=%MSYS2%\mingw64\bin;%PATH%"
if not exist build\obj\x64 mkdir build\obj\x64

set "TESTS=1"
if /i "%~1"=="--no-tests" (
    set "TESTS=0"
    shift
)

echo == Tables
python tools\gen_tables.py || goto failed

if "%TESTS%"=="1" (
    echo == Editor tests
    "%GXX64%" -std=c++17 -Wall -Wextra -O1 -Isrc\editor -Igenerated tests\editor_test.cpp src\editor\legacy.cpp src\editor\legacy_more.cpp src\editor\docx.cpp src\editor\textfile.cpp -o build\editor_test.exe || goto failed
    build\editor_test.exe || goto failed
)

echo == Sulekhanee Editor
"%MSYS2%\mingw64\bin\windres.exe" -Isrc\editor -Igenerated src\editor\editor.rc -O coff -o build\obj\x64\editor_res.o || goto failed
"%GXX64%" -std=c++17 -O2 -Wall -Wextra -municode -mwindows -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00 -Isrc\editor -Isrc\engine -Igenerated src\editor\editor.cpp src\editor\legacy.cpp src\editor\legacy_more.cpp src\editor\docx.cpp src\editor\textfile.cpp src\engine\engine.cpp src\engine\customkeys.cpp build\obj\x64\editor_res.o -static -s -limm32 -lcomctl32 -lcomdlg32 -lshell32 -lole32 -loleaut32 -luuid -luser32 -lgdi32 -o build\SulekhaneeEditor.exe || goto failed

if "%TESTS%"=="1" (
    echo == Editor self-test
    start "" /wait build\SulekhaneeEditor.exe --selftest build\editor_selftest.txt
    if exist build\editor_selftest.txt type build\editor_selftest.txt
)

rem the manual and the key page open from the Help and Language menus (F1)
copy /y docs\USER_MANUAL.html build\ >nul
copy /y docs\KEYBOARDS.html build\ >nul

if "%SULEKHANEE_NO_START%"=="1" exit /b 0
echo == Starting build\SulekhaneeEditor.exe
if "%~1"=="" (
    start "" build\SulekhaneeEditor.exe
) else (
    start "" build\SulekhaneeEditor.exe "%~f1"
)
exit /b 0

:failed
echo.
echo The build stopped. The messages above say why.
if not "%SULEKHANEE_NO_START%"=="1" pause
exit /b 1

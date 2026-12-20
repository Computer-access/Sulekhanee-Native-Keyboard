@echo off
rem Sulekhanee Native Keyboard - build the keyboard DLLs.
rem
rem   build.cmd              everything: tables, tests, all DLLs (x64 + x86), smoke tests
rem   build.cmd test         tables and unit tests only
rem   build.cmd KN HI        only the listed languages (ids in tools\languages.py)
rem
rem Needs: MSYS2 (C:\msys64, or set MSYS2=...) with the mingw64 and mingw32 g++
rem        toolchains, and Python 3. See docs\BUILD.md.
rem Output: build\SULEKHANEE_<ID>64.dll and build\SULEKHANEE_<ID>32.dll
setlocal EnableDelayedExpansion
cd /d "%~dp0"
if "%MSYS2%"=="" set "MSYS2=C:\msys64"
set "GXX64=%MSYS2%\mingw64\bin\g++.exe"
set "GXX32=%MSYS2%\mingw32\bin\g++.exe"
if not exist "%GXX64%" goto no_gxx
if not exist "%GXX32%" goto no_gxx
where python >nul 2>nul || goto no_python
if not exist build\obj\x64 mkdir build\obj\x64
if not exist build\obj\x86 mkdir build\obj\x86

echo == Tables
python tools\gen_tables.py || exit /b 1
python tools\test_layouts.py || exit /b 1
call generated\languages.cmd

echo == Engine tests
set "PATH64=%MSYS2%\mingw64\bin;%PATH%"
set "PATH32=%MSYS2%\mingw32\bin;%PATH%"
set "PATH=%PATH64%"
"%GXX64%" -std=c++17 -Wall -Wextra -O1 -Isrc\engine -Igenerated tests\engine_test.cpp src\engine\engine.cpp src\engine\customkeys.cpp -o build\engine_test.exe || exit /b 1
build\engine_test.exe || exit /b 1
echo == Editor tests
"%GXX64%" -std=c++17 -Wall -Wextra -O1 -Isrc\editor -Igenerated tests\editor_test.cpp src\editor\legacy.cpp src\editor\legacy_more.cpp src\editor\docx.cpp src\editor\textfile.cpp -o build\editor_test.exe || exit /b 1
build\editor_test.exe || exit /b 1
rem D36: language-list repair (made-up list) and the TSF reader; changes nothing
powershell -NoProfile -ExecutionPolicy Bypass -File tests\langlist_test.ps1 || exit /b 1
if /i "%~1"=="test" exit /b 0

rem languages to build: arguments, or all
set "BUILD_LANGS=%*"
if "%BUILD_LANGS%"=="" set "BUILD_LANGS=%LANGS%"

set "CFLAGS=-std=c++17 -O2 -Wall -Wextra -DUNICODE -D_UNICODE -DWIN32_LEAN_AND_MEAN -Isrc\engine -Isrc\tsf -Igenerated"
set "LFLAGS=-shared -static -static-libgcc -static-libstdc++ -s"
set "LIBS=-lole32 -loleaut32 -luuid -ladvapi32 -luser32"
rem x86: export undecorated names (the .def lists them without @N)
set "X86=-Wl,--kill-at -Wl,--enable-stdcall-fixup"

echo == Shared code (x64, x86)
set "PATH=%PATH64%"
"%GXX64%" %CFLAGS% -c src\engine\engine.cpp -o build\obj\x64\engine.o || exit /b 1
"%GXX64%" %CFLAGS% -c src\engine\customkeys.cpp -o build\obj\x64\customkeys.o || exit /b 1
"%GXX64%" %CFLAGS% -c src\tsf\textservice.cpp -o build\obj\x64\textservice.o || exit /b 1
set "PATH=%PATH32%"
"%GXX32%" %CFLAGS% -c src\engine\engine.cpp -o build\obj\x86\engine.o || exit /b 1
"%GXX32%" %CFLAGS% -c src\engine\customkeys.cpp -o build\obj\x86\customkeys.o || exit /b 1
"%GXX32%" %CFLAGS% -c src\tsf\textservice.cpp -o build\obj\x86\textservice.o || exit /b 1
rem version information of the text service DLLs (product name and version for code signing)
"%MSYS2%\mingw32\bin\windres.exe" -F pe-i386 -Igenerated src\tsf\tsf.rc -O coff -o build\obj\x86\tsf_res.o || exit /b 1
set "PATH=%PATH64%"
"%MSYS2%\mingw64\bin\windres.exe" -F pe-x86-64 -Igenerated src\tsf\tsf.rc -O coff -o build\obj\x64\tsf_res.o || exit /b 1
set "PATH=%PATH32%"

echo == Smoke-test programs
"%GXX32%" -std=c++17 -municode -O1 -static tests\smoke_test.cpp -lole32 -luuid -o build\smoke32.exe || exit /b 1
set "PATH=%PATH64%"
"%GXX64%" -std=c++17 -municode -O1 -static tests\smoke_test.cpp -lole32 -luuid -o build\smoke64.exe || exit /b 1

for %%L in (%BUILD_LANGS%) do (
    echo == %%L
    set "PATH=%PATH64%"
    "%GXX64%" %CFLAGS% %LFLAGS% -DPRODUCT_%%L src\tsf\dllmain.cpp build\obj\x64\textservice.o build\obj\x64\engine.o build\obj\x64\customkeys.o build\obj\x64\tsf_res.o src\tsf\sulekhanee.def %LIBS% -o build\SULEKHANEE_%%L64.dll || exit /b 1
    set "PATH=%PATH32%"
    "%GXX32%" %CFLAGS% %LFLAGS% %X86% -DPRODUCT_%%L src\tsf\dllmain.cpp build\obj\x86\textservice.o build\obj\x86\engine.o build\obj\x86\customkeys.o build\obj\x86\tsf_res.o src\tsf\sulekhanee.def %LIBS% -o build\SULEKHANEE_%%L32.dll || exit /b 1
    build\smoke64.exe build\SULEKHANEE_%%L64.dll !CLSID_%%L! >nul || (echo smoke test failed: %%L x64 & exit /b 1)
    build\smoke32.exe build\SULEKHANEE_%%L32.dll !CLSID_%%L! >nul || (echo smoke test failed: %%L x86 & exit /b 1)
)

echo == Keyboard layout DLLs (MSKLC style: x64, WOW64, x86)
if not exist build\kbd\x64 mkdir build\kbd\x64
if not exist build\kbd\wow64 mkdir build\kbd\wow64
if not exist build\kbd\x86 mkdir build\kbd\x86
set "KFLAGS=-O2 -Wall -Wextra -ffreestanding -fno-asynchronous-unwind-tables -fno-ident -nostdlib -shared -s -Isrc\kbd"
set "K86=-Wl,--entry=_KbdDllEntry@12 -Wl,--kill-at -Wl,--enable-stdcall-fixup"
set "PATH=%PATH64%"
"%MSYS2%\mingw64\bin\gcc.exe" -O1 -o build\kbd_check64.exe tests\kbd_check.c || exit /b 1
set "PATH=%PATH32%"
"%MSYS2%\mingw32\bin\gcc.exe" -O1 -DKBD_WOW64 -o build\kbd_check_wow.exe tests\kbd_check.c || exit /b 1
"%MSYS2%\mingw32\bin\windres.exe" -F pe-i386 -Igenerated src\kbd\kbd.rc -O coff -o build\obj\x86\kbd_res.o || exit /b 1
set "PATH=%PATH64%"
"%MSYS2%\mingw64\bin\windres.exe" -F pe-x86-64 -Igenerated src\kbd\kbd.rc -O coff -o build\obj\x64\kbd_res.o || exit /b 1
for %%L in (%BUILD_LANGS%) do (
    set "KL=%%L"
    call :lower KL
    set "PATH=%PATH64%"
    "%MSYS2%\mingw64\bin\gcc.exe" %KFLAGS% generated\kbd_!KL!.c build\obj\x64\kbd_res.o src\kbd\kbd.def -Wl,--entry=KbdDllEntry -Wl,--image-base,0x180000000 -o build\kbd\x64\kbdsul!KL!.dll || exit /b 1
    set "PATH=%PATH32%"
    "%MSYS2%\mingw32\bin\gcc.exe" %KFLAGS% -DKBD_WOW64 generated\kbd_!KL!.c build\obj\x86\kbd_res.o src\kbd\kbd.def %K86% -o build\kbd\wow64\kbdsul!KL!.dll || exit /b 1
    "%MSYS2%\mingw32\bin\gcc.exe" %KFLAGS% generated\kbd_!KL!.c build\obj\x86\kbd_res.o src\kbd\kbd.def %K86% -o build\kbd\x86\kbdsul!KL!.dll || exit /b 1
    build\kbd_check64.exe build\kbd\x64\kbdsul!KL!.dll >nul || (echo layout check failed: %%L x64 & exit /b 1)
    build\kbd_check_wow.exe build\kbd\wow64\kbdsul!KL!.dll >nul || (echo layout check failed: %%L WOW64 & exit /b 1)
)

echo == Settings program
set "PATH=%PATH64%"
"%MSYS2%\mingw64\bin\windres.exe" -Isrc\settings -Igenerated src\settings\settings.rc -O coff -o build\obj\x64\settings_res.o || exit /b 1
"%GXX64%" -std=c++17 -O2 -Wall -Wextra -municode -mwindows -DUNICODE -D_UNICODE -Isrc\settings -Isrc\engine -Igenerated src\settings\settings.cpp src\settings\mykeys.cpp src\engine\customkeys.cpp build\obj\x64\settings_res.o -static -s -lcomctl32 -lcrypt32 -ladvapi32 -lshell32 -luser32 -o build\SulekhaneeSettings.exe || exit /b 1

echo == Sulekhanee Editor (D34)
"%MSYS2%\mingw64\bin\windres.exe" -Isrc\editor -Igenerated src\editor\editor.rc -O coff -o build\obj\x64\editor_res.o || exit /b 1
"%GXX64%" -std=c++17 -O2 -Wall -Wextra -municode -mwindows -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00 -Isrc\editor -Isrc\engine -Igenerated src\editor\editor.cpp src\editor\legacy.cpp src\editor\legacy_more.cpp src\editor\docx.cpp src\editor\textfile.cpp src\engine\engine.cpp src\engine\customkeys.cpp build\obj\x64\editor_res.o -static -s -limm32 -lcomctl32 -lcomdlg32 -lshell32 -lole32 -loleaut32 -luuid -luser32 -lgdi32 -o build\SulekhaneeEditor.exe || exit /b 1
rem the real window and text box, typing fed in as key messages (no screen reader needed)
start "" /wait build\SulekhaneeEditor.exe --selftest build\editor_selftest.txt
set "SELFTEST=%ERRORLEVEL%"
if exist build\editor_selftest.txt type build\editor_selftest.txt
if not "%SELFTEST%"=="0" (echo editor self-test failed & exit /b 1)

echo == Done: build\SULEKHANEE_*.dll for %BUILD_LANGS%, build\SulekhaneeSettings.exe, build\SulekhaneeEditor.exe
exit /b 0

:lower
rem lower-case the variable named %1 (language ids are letters only)
for %%A in (a b c d e f g h i j k l m n o p q r s t u v w x y z) do call set "%1=%%%1:%%A=%%A%%"
exit /b 0

:no_gxx
echo MSYS2 MinGW g++ not found under "%MSYS2%". Install MSYS2 and run in its shell:
echo     pacman -S mingw-w64-x86_64-gcc mingw-w64-i686-gcc
echo or set MSYS2 to your MSYS2 folder. See docs\BUILD.md.
exit /b 1

:no_python
echo Python 3 not found on PATH. See docs\BUILD.md.
exit /b 1

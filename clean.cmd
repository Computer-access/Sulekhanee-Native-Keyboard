@echo off
rem Delete everything the build makes (build\, output\, generated files).
setlocal
cd /d "%~dp0"
if exist build rmdir /s /q build
if exist output rmdir /s /q output
if exist generated rmdir /s /q generated
for /d /r tools %%D in (__pycache__) do if exist "%%D" rmdir /s /q "%%D"
echo == Clean

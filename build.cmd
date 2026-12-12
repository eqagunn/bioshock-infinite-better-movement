@echo off
setlocal
cd /d "%~dp0"
rem Run in an x86 Native Tools command prompt with clang-cl and Windows SDK installed.
if not exist build mkdir build
if not exist dist mkdir dist
clang-cl --target=i686-pc-windows-msvc /c /O2 /GS- /GR- /EHs-c- /Zl /arch:SSE2 /Fobuild\mod.obj BioShockInfiniteBetterMovement.cpp || exit /b 1
rc /nologo /fo build\mod.res BioShockInfiniteBetterMovement.rc || exit /b 1
link /nologo /dll /machine:x86 /entry:DllMain@12 /nodefaultlib /dynamicbase /nxcompat /out:dist\BioShockInfiniteBetterMovement.asi /implib:build\mod.lib build\mod.obj build\mod.res kernel32.lib user32.lib || exit /b 1
copy /y BioShockInfiniteBetterMovement.ini dist\ >nul || exit /b 1
copy /y LICENSE dist\ >nul || exit /b 1
copy /y readme-release.htm dist\readme.htm >nul || exit /b 1

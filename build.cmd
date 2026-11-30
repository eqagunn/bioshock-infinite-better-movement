@echo off
setlocal
pushd "%~dp0" || exit /b 1
set "NAME=BioShockInfiniteBetterMovement"
rem Run from the x86 Native Tools Command Prompt for Visual Studio.
where cl >nul 2>&1 || goto :tools
where rc >nul 2>&1 || goto :tools
where link >nul 2>&1 || goto :tools
if not exist build mkdir build || goto :fail
if not exist dist mkdir dist || goto :fail
rc /nologo /fo "build\%NAME%.res" "%NAME%.rc" || goto :fail
cl /nologo /c /O2 /GS- /GR- /Zl /Oi /std:c++17 /arch:SSE2 "%NAME%.cpp" /Fo:"build\%NAME%.obj" || goto :fail
link /nologo /DLL /ENTRY:DllMain@12 /MACHINE:X86 /NODEFAULTLIB /SUBSYSTEM:WINDOWS /DYNAMICBASE /NXCOMPAT /OUT:"dist\%NAME%.asi" /IMPLIB:"build\%NAME%.lib" "build\%NAME%.obj" "build\%NAME%.res" kernel32.lib user32.lib || goto :fail
copy /y "%NAME%.ini" "dist\%NAME%.ini" >nul || goto :fail
copy /y "readme-release.htm" "dist\readme.htm" >nul || goto :fail
copy /y "LICENSE" "dist\LICENSE" >nul || goto :fail
echo Build complete: dist\%NAME%.asi, dist\%NAME%.ini, dist\readme.htm, dist\LICENSE
popd
exit /b 0
:tools
echo Run build.cmd from an x86 Native Tools Command Prompt with the Windows SDK installed.
:fail
popd
exit /b 1

@echo off
rem Builds VI-CopBlips.dll. Set VODKA_DIR to your VODKA folder to also install it into VODKA_DIR\mods.
rem   example:  set VODKA_DIR=C:\Games\VODKA  then  build.bat
cd /d "%~dp0"
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
if not defined VS (echo Visual Studio C++ build tools not found & exit /b 1)
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1 || exit /b 1
if /I "%~1"=="vise" goto vise
rem /MT links the C++ runtime in, so the DLL works on PCs without the VC++ redistributable
cl /nologo /O2 /MT /EHsc /std:c++20 /W4 /wd4324 /DNOMINMAX /utf-8 /LD VI-CopBlips.cpp runtime.cpp /link /OUT:VI-CopBlips.dll kernel32.lib user32.lib || exit /b 1
del *.obj VI-CopBlips.exp VI-CopBlips.lib 2>nul
if defined VODKA_DIR copy /y VI-CopBlips.dll "%VODKA_DIR%\mods\" >nul && echo Installed to %VODKA_DIR%\mods
exit /b 0

:vise
if not defined VISE_SDK_INCLUDE (echo Set VISE_SDK_INCLUDE to the folder containing vise.h. & exit /b 1)
if not exist "%VISE_SDK_INCLUDE%\vise.h" (echo vise.h not found in VISE_SDK_INCLUDE. & exit /b 1)
cl /nologo /O2 /MT /EHsc /std:c++20 /W4 /wd4324 /DNOMINMAX /DCOPBLIPS_VISE /I"%VISE_SDK_INCLUDE%" /utf-8 /LD VI-CopBlips.cpp vise_runtime.cpp /link /OUT:VI-CopBlips.asi kernel32.lib || exit /b 1
exit /b 0

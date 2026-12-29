@echo off
rem Builds and runs the tests. Set VISE_SDK_INCLUDE first.
cd /d "%~dp0"
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath`) do set "VS=%%i"
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1 || exit /b 1
cl /nologo /MT /EHsc /std:c++20 /W3 /D_CRT_SECURE_NO_WARNINGS /DNOMINMAX /DCOPBLIPS_VISE /I"%VISE_SDK_INCLUDE%" /utf-8 test.cpp /Fe:test.exe || exit /b 1
"%~dp0test.exe"

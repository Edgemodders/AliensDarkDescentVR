@echo off
rem Usage: build.bat [tests ^| plugin]     (nothing = both)
rem Results go to the "build" folder. Nothing is installed.
setlocal
cd /d "%~dp0"
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" echo Visual Studio Build Tools 2022 not found. See BUILD.md. & exit /b 1
set "VS="
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
if not defined VS echo The "Desktop development with C++" workload is not installed. See BUILD.md. & exit /b 1
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul || exit /b 1
if not exist build mkdir build
if /i "%~1"=="plugin" goto plugin
for %%t in (test_router test_hud test_aim) do (
  cl /nologo /std:c++20 /EHsc /O2 /W3 /Isource tests\%%t.cpp user32.lib /Fo:build\ /Fe:build\%%t.exe || exit /b 2
  build\%%t.exe || exit /b 3
)
if /i "%~1"=="tests" exit /b 0
:plugin
cl /nologo /std:c++20 /EHsc /O2 /W3 /wd4244 /MT /LD /Isource\uevr_include source\plugin.cpp user32.lib /Fo:build\ /Fe:build\dark_descent_mouse.dll || exit /b 4
echo Built build\dark_descent_mouse.dll

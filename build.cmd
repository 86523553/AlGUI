@echo off
rem ===========================================================================
rem  AlGUI build script
rem  Locates Visual Studio dynamically via vswhere (never hardcode install path),
rem  then configures/builds with CMake + NMake Makefiles inside vcvars64.
rem  NOTE: keep this file ASCII-only and CRLF-terminated - cmd.exe reads batch
rem        files in the OEM codepage and mis-parses LF-only line endings.
rem  Usage: build.cmd [Debug|Release]     default: Release
rem ===========================================================================
setlocal enabledelayedexpansion
set "CFG=%~1"
if "%CFG%"=="" set "CFG=Release"

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
  echo [AlGUI] vswhere.exe not found
  exit /b 1
)

rem -prerelease: also accept Visual Studio Insiders / preview builds
set "VSPATH="
for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -prerelease -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSPATH=%%i"
if "%VSPATH%"=="" (
  echo [AlGUI] Visual Studio with C++ toolset not found
  exit /b 1
)
echo [AlGUI] Visual Studio: %VSPATH%

call "%VSPATH%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 (
  echo [AlGUI] vcvars64 initialization failed
  exit /b 1
)

set "ROOT=%~dp0"
set "BUILDDIR=%ROOT%build\%CFG%"

cmake -S "%ROOT%." -B "%BUILDDIR%" -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=%CFG% -DALGUI_BACKEND=d2d
if errorlevel 1 exit /b 1

cmake --build "%BUILDDIR%"
if errorlevel 1 exit /b 1

echo [AlGUI] build ok: %BUILDDIR%\algui_gallery.exe
endlocal

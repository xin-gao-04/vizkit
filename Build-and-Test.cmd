@echo off
setlocal
cd /d "%~dp0" || exit /b 1
if not defined QT_ROOT (
    echo QT_ROOT is required. Set it to the root of an x64 Qt 5.12 MSVC kit. 1>&2
    exit /b 1
)
if not exist "%QT_ROOT%\lib\Qt5Widgets.lib" (
    echo QT_ROOT must point to an x64 Qt 5.12 MSVC kit. 1>&2
    exit /b 1
)
if not exist "build\tmp" mkdir "build\tmp" || exit /b 1
set "TEMP=%CD%\build\tmp"
set "TMP=%TEMP%"
set "VSCMD_SKIP_SENDTELEMETRY=1"
if /i not "%VSCMD_ARG_TGT_ARCH%"=="x64" (
    call :init_msvc || exit /b 1
)
set "PATH=%QT_ROOT%\bin;%PATH%"
set "QT_PLUGIN_PATH=%QT_ROOT%\plugins"
set "QT_QPA_PLATFORM=offscreen"
if not defined QT_QPA_FONTDIR set "QT_QPA_FONTDIR=%SystemRoot%\Fonts"
set "BENCH=OFF"
if /i "%~1"=="--bench" set "BENCH=ON"

cmake -S . -B build -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=%QT_ROOT%" -DVIZKIT_BUILD_EXAMPLES=ON -DVIZKIT_BUILD_TESTS=ON -DVIZKIT_BUILD_BENCHMARK=%BENCH% || exit /b 1
cmake --build build || exit /b 1
cmake -E chdir build ctest --output-on-failure -LE benchmark || exit /b 1

if "%BENCH%"=="ON" (
    cmake -E chdir build ctest -V -L benchmark || exit /b 1
)
echo Build and tests passed.
exit /b 0

:init_msvc
if defined VCVARS64 goto call_vcvars
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" for /f "usebackq delims=" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VCVARS64=%%I\VC\Auxiliary\Build\vcvars64.bat"
:call_vcvars
if not defined VCVARS64 goto missing_msvc
if not exist "%VCVARS64%" goto missing_msvc
call "%VCVARS64%"
exit /b %ERRORLEVEL%

:missing_msvc
echo Use an x64 VS Native Tools prompt or set VCVARS64 to vcvars64.bat. 1>&2
exit /b 1

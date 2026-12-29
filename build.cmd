@echo off
setlocal EnableExtensions
pushd "%~dp0" || exit /b 1
for /f "tokens=2 delims=:" %%C in ('chcp') do set "old_cp=%%C"
if defined VSCMD_VER goto ready
set "vswhere=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%vswhere%" goto missing
for /f "usebackq tokens=*" %%V in (`"%vswhere%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "vsdir=%%V"
if not defined vsdir goto missing
call "%vsdir%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 -no_logo || goto fail
:ready
if /i not "%VSCMD_ARG_TGT_ARCH%"=="x64" goto missing
rem Keep MSVC /showIncludes in the same encoding at configure and build time.
chcp 65001 >nul
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DVIPER4HOST_TESTS=ON || goto fail
cmake --build build --parallel 8 || goto fail
ctest --test-dir build --output-on-failure || goto fail
cmake --install build --prefix out/ViPER4Host-Win64 || goto fail
echo Ready in out\ViPER4Host-Win64
set "result=0"
goto done
:missing
echo Please install Visual Studio C++ build tools and run from an x64 environment.
:fail
set "result=1"
:done
if defined old_cp chcp %old_cp% >nul
popd
exit /b %result%

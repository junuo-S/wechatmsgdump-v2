@echo off
rem ===========================================================================
rem cpp_hook_demo - one-click build
rem
rem   build.bat            build Release
rem   build.bat Debug      build Debug
rem
rem Output goes to <repo-root>\build-demo (sibling of this source folder).
rem Visual Studio generator is used, so no vcvars call is needed: CMake finds
rem the MSVC toolchain by itself.
rem
rem NOTE: keep this file pure ASCII with CRLF line endings - cmd.exe misparses
rem non-ASCII / LF-only batch files.
rem ===========================================================================
setlocal

for %%I in ("%~dp0.") do set "SRC_DIR=%%~fI"
for %%I in ("%~dp0..\build-demo") do set "BUILD_DIR=%%~fI"
set "CONFIG=%~1"
if "%CONFIG%"=="" set "CONFIG=Release"

echo [1/2] configure "%SRC_DIR%" -^> "%BUILD_DIR%"
cmake -S "%SRC_DIR%" -B "%BUILD_DIR%" -A x64
if errorlevel 1 goto fail

echo [2/2] build config=%CONFIG%
cmake --build "%BUILD_DIR%" --config "%CONFIG%"
if errorlevel 1 goto fail

echo.
echo artifacts:
echo   %BUILD_DIR%\bin\%CONFIG%\wechat_keyhook.dll
echo   %BUILD_DIR%\bin\%CONFIG%\wechat_inject.exe
echo.
echo usage:
echo   %BUILD_DIR%\bin\%CONFIG%\wechat_inject.exe ^<PID^> %BUILD_DIR%\bin\%CONFIG%\wechat_keyhook.dll
exit /b 0

:fail
echo.
echo build failed, errorlevel=%errorlevel%
exit /b %errorlevel%

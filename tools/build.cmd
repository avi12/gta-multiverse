@echo off
rem Configure and build the x86 plugins with the MSVC Build Tools, then
rem optionally install them: tools\build.cmd [preset] ["<San Andreas folder>"]
rem preset: x86-release (default) or x86-test (test harness).
rem "--configure-only" instead of a folder stops after configuring (lint uses it).
setlocal
set "VS=%ProgramFiles(x86)%\Microsoft Visual Studio\18\BuildTools"
call "%VS%\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul || exit /b 1
set "PATH=%VS%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%VS%\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;%PATH%"
cd /d "%~dp0.."
set "PRESET=%~1"
if "%PRESET%"=="" set "PRESET=x86-release"
cmake --preset %PRESET% || exit /b 1
if "%~2"=="--configure-only" exit /b 0
cmake --build --preset %PRESET% || exit /b 1
if not "%~2"=="" cmake --install build\%PRESET% --prefix "%~2" || exit /b 1

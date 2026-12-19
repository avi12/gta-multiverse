@echo off
rem Configure and build the x86 plugins with the MSVC Build Tools, then
rem optionally install them: tools\build.cmd [preset] ["<San Andreas folder>"]
rem preset: x86-release (default) or x86-test (test harness).
rem "--configure-only" instead of a folder stops after configuring (lint uses it).
setlocal
call "%~dp0msvc_env.cmd" || exit /b 1
cd /d "%~dp0.."
set "PRESET=%~1"
if "%PRESET%"=="" set "PRESET=x86-release"
cmake --preset %PRESET% || exit /b 1
if "%~2"=="--configure-only" exit /b 0
cmake --build --preset %PRESET% || exit /b 1
rem A third argument "live" installs only what a running game can swap in.
set "COMPONENT="
if "%~3"=="live" set "COMPONENT=--component live"
if not "%~2"=="" cmake --install build\%PRESET% --prefix "%~2" %COMPONENT% || exit /b 1

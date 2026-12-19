@echo off
rem Builds the x64 capture helper into build\capture. `build.cmd test` then runs
rem it against an off-screen window of the test's own and exits non-zero on
rem failure.
setlocal
set "VS=%ProgramFiles(x86)%\Microsoft Visual Studio\18\BuildTools"
set "PATH=%VS%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%VS%\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;%PATH%"
cd /d "%~dp0..\.."
call "%VS%\VC\Auxiliary\Build\vcvarsall.bat" amd64 >nul || exit /b 1
cmake -S tools\capture -B build\capture -G Ninja -DCMAKE_BUILD_TYPE=Release >nul || exit /b 1
cmake --build build\capture || exit /b 1
if /i not "%~1"=="test" exit /b 0
build\capture\capture_test.exe "%CD%\build\capture\multiverse_capture.exe"
exit /b %ERRORLEVEL%

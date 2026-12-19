@echo off
rem Builds the frame bridge test for x86 and x64 and runs the two together.
rem Opens no window and makes no sound; exits non-zero on failure.
setlocal
set "VS=%ProgramFiles(x86)%\Microsoft Visual Studio\18\BuildTools"
set "PATH=%VS%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%VS%\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;%PATH%"
cd /d "%~dp0..\.."
call :build x86 || exit /b 1
call :build amd64 || exit /b 1
build\bridge_test\x86\bridge_test.exe host "%CD%\build\bridge_test\amd64\bridge_test.exe"
exit /b %ERRORLEVEL%

:build
setlocal
call "%VS%\VC\Auxiliary\Build\vcvarsall.bat" %1 >nul || exit /b 1
cmake -S tools\bridge_test -B build\bridge_test\%1 -G Ninja -DCMAKE_BUILD_TYPE=Release >nul || exit /b 1
cmake --build build\bridge_test\%1 || exit /b 1
exit /b 0

@echo off
rem Build a guest engine DLL with the MSVC Build Tools (x86, D3D9).
rem Usage: engines\build.cmd re3^|revc ["<build dir>"]   Run "bun engines/setup.ts" first.
setlocal
set "SRC=%~dp0checkout\%~1"
if "%~1"=="" exit /b 2
if not exist "%SRC%\CMakeLists.txt" (
  echo %SRC% is missing: run "bun engines/setup.ts" first
  exit /b 1
)
set "VS=%ProgramFiles(x86)%\Microsoft Visual Studio\18\BuildTools"
call "%VS%\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul || exit /b 1
set "PATH=%VS%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%VS%\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;%PATH%"
set "V=%SRC%\vendor"
set "BLD=%~2"
if "%BLD%"=="" set "BLD=%~dp0..\build\engines\%~1"
if not exist "%~dp0..\build\openal\multiverse_openal.lib" (
  echo OpenAL is missing: run "bun engines/setup.ts" first
  exit /b 1
)
set "OAL=%~dp0..\build\openal"
rem Every time, so a changed library path reaches an existing build folder.
(
  cmake -S "%SRC%" -B "%BLD%" -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo ^
    -DLIBRW_PLATFORM=D3D9 -DLIBRW_PLATFORM_D3D9=ON ^
    -DRE3_MULTIVERSE_GUEST=ON -DREVC_MULTIVERSE_GUEST=ON ^
    "-DOPENAL_INCLUDE_DIR=%OAL%\openal-soft-1.25.2-bin\include" ^
    "-DOPENAL_LIBRARY=%OAL%\multiverse_openal.lib" ^
    "-Dmpg123_INCLUDE_DIR=%V%\mpg123\include" ^
    "-Dmpg123_LIBRARIES=%V%\mpg123\lib\Win32\libmpg123-0.lib" || exit /b 1
)
cmake --build "%BLD%" -- -k 0 || exit /b 1

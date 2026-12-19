@echo off
rem Build multiverse_gta5.asi (x64). Usage: tools\gta5\build.cmd
rem Script Hook V's SDK is not ours to commit: unpack it to build\scripthookv\sdk.
setlocal
set "R=%~dp0..\.."
if not exist "%R%\build\scripthookv\sdk\inc\main.h" (
  echo Script Hook V SDK is missing: build\scripthookv\sdk
  exit /b 1
)
set "VS=%ProgramFiles(x86)%\Microsoft Visual Studio\18\BuildTools"
call "%VS%\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul || exit /b 1
if not exist "%R%\build\gta5" mkdir "%R%\build\gta5"
set FLAGS=/nologo /LD /O2 /MT /std:c++20 /EHsc /W4 /WX /permissive- /D_CRT_SECURE_NO_WARNINGS /DNOMINMAX /I "%R%\src" /external:W0 /external:I "%R%\build\scripthookv\sdk\inc"
set LIBS="%R%\build\scripthookv\sdk\lib\ScriptHookV.lib" user32.lib
if not exist "%R%\build\gta5\host" mkdir "%R%\build\gta5\host"
rem The loader, which only a restart replaces; skipped while the game holds it.
rem usage: tools\gta5\build.cmd [gameplay]
rem The logic is also installed where the running loader picks it up.
if "%~1"=="gameplay" goto gameplay
cl %FLAGS% "%R%\src\plugins\gta5\host.cc" "%R%\src\core\files\log.cc" ^
  "%R%\src\core\files\shadow_copy.cc" /Fo"%R%\build\gta5\host\\" ^
  /Fe"%R%\build\gta5\multiverse_gta5.asi" /link %LIBS% || exit /b 1
:gameplay
cl %FLAGS% "%R%\src\plugins\gta5\gameplay.cc" "%R%\src\plugins\gta5\camera_math.cc" ^
  "%R%\src\plugins\gta5\depth\rays.cc" "%R%\src\plugins\gta5\depth\scan.cc" ^
  "%R%\src\plugins\gta5\pose_feed.cc" "%R%\src\plugins\gta5\scripted_camera.cc" ^
  "%R%\src\plugins\gta5\visit\doorstep.cc" "%R%\src\plugins\gta5\visit\visit.cc" ^
  "%R%\src\portal\portal_math.cc" "%R%\src\core\windows\foreground.cc" ^
  "%R%\src\bridge\channel.cc" "%R%\src\bridge\shared_region.cc" "%R%\src\core\files\log.cc" ^
  /Fo"%R%\build\gta5\\" /Fe"%R%\build\gta5\multiverse_gta5_gameplay.dll" ^
  /link %LIBS% || exit /b 1
if not exist "%LOCALAPPDATA%\gta-multiverse\gta5" mkdir "%LOCALAPPDATA%\gta-multiverse\gta5"
copy /y "%R%\build\gta5\multiverse_gta5_gameplay.dll" "%LOCALAPPDATA%\gta-multiverse\gta5\" >nul

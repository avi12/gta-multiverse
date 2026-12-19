@echo off
rem Test the GTA V camera arithmetic; no game or SDK. Usage: tools\gta5\test.cmd
setlocal
set "R=%~dp0..\.."
set "VS=%ProgramFiles(x86)%\Microsoft Visual Studio\18\BuildTools"
call "%VS%\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul || exit /b 1
if not exist "%R%\build\gta5\test" mkdir "%R%\build\gta5\test"
cl /nologo /O2 /MT /std:c++20 /EHsc /W4 /WX /permissive- /DNOMINMAX /I "%R%\src" ^
  "%~dp0camera_math_test.cc" "%R%\src\plugins\gta5\camera_math.cc" ^
  /Fo"%R%\build\gta5\test\\" /Fe"%R%\build\gta5\test\camera_math_test.exe" || exit /b 1
"%R%\build\gta5\test\camera_math_test.exe" || exit /b 1
cl /nologo /O2 /MT /std:c++20 /EHsc /W4 /WX /permissive- /DNOMINMAX /I "%R%\src" ^
  "%~dp0crossing_test.cc" "%R%\src\plugins\gta5\visit\doorstep.cc" "%R%\src\portal\portal_math.cc" ^
  /Fo"%R%\build\gta5\test\\" /Fe"%R%\build\gta5\test\crossing_test.exe" || exit /b 1
"%R%\build\gta5\test\crossing_test.exe" || exit /b 1
cl /nologo /O2 /MT /std:c++20 /EHsc /W4 /WX /permissive- /DNOMINMAX /I "%R%\src" ^
  "%~dp0rays_test.cc" "%R%\src\plugins\gta5\depth\rays.cc" "%R%\src\plugins\gta5\camera_math.cc" ^
  /Fo"%R%\build\gta5\test\\" /Fe"%R%\build\gta5\test\rays_test.exe" || exit /b 1
"%R%\build\gta5\test\rays_test.exe" || exit /b 1
cl /nologo /O2 /MT /std:c++20 /EHsc /W4 /WX /permissive- /DNOMINMAX /I "%R%\src" ^
  "%~dp0thin_filter_test.cc" "%R%\src\portal\thin_filter.cc" ^
  /Fo"%R%\build\gta5\test\\" /Fe"%R%\build\gta5\test\thin_filter_test.exe" || exit /b 1
"%R%\build\gta5\test\thin_filter_test.exe"

@echo off
rem Build test_host.exe (x86). Usage: tools\test_host\build.cmd "<out dir>"
setlocal
set "VS=%ProgramFiles(x86)%\Microsoft Visual Studio\18\BuildTools"
call "%VS%\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul || exit /b 1
if not exist "%~1" mkdir "%~1"
cl /nologo /EHsc /O2 /std:c++20 /W4 /I "%~dp0..\..\src" /I "%~dp0.." ^
  "%~dp0test_host.cc" "%~dp0crash_report.cc" "%~dp0..\..\src\core\files\bitmap.cc" /Fo"%~1\\" /Fe"%~1\test_host.exe" ^
  /link d3d9.lib user32.lib dbghelp.lib || exit /b 1

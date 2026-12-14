@echo off
:: CI GUI smoke test: runs the test_gui fixture ci-smoke on the x64 build, else the Win32 build.
:: Any non-zero exit of RunGuiTests.ps1 (failed test, nothing selected, setup error) fails the step.
setlocal enableextensions
set "NP3_EXE=%~dp0..\Bin\Release_x64_v145\Notepad3.exe"
if not exist "%NP3_EXE%" set "NP3_EXE=%~dp0..\Bin\Release_x86_v145\Notepad3.exe"
if not exist "%NP3_EXE%" (
  echo *** ERROR: no Notepad3.exe in Bin\Release_x64_v145 or Bin\Release_x86_v145
  exit /b 3
)
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0test_gui\RunGuiTests.ps1" -Tests ci-smoke -Binary "%NP3_EXE%"
exit /b %ERRORLEVEL%

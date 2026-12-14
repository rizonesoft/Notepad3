@echo off
setlocal EnableDelayedExpansion
set _THISDIR_=%~dp0
rem remove trailing back-slash
set _THISDIR_=!_THISDIR_:~,-1!
rem  transform to foward-slash
::~set "_THISDIR_=%_THISDIR_:\=/%"
pushd %_THISDIR_%
::cls


rem Use the repository's optional .venv; without it, python.exe from PATH.
call :RESOLVE_PATH _VENV_ "%_THISDIR_%\..\..\.venv\Scripts"
set _VENV_ACTIVE_=
if exist "%_VENV_%\activate.bat" (
    call "%_VENV_%\activate.bat"
    set _VENV_ACTIVE_=1
)

set _CMD_=python.exe -I -S "%~dpn0.py"

set _EXITCODE_=0
echo.Calling: %_CMD_%
%_CMD_%
if not [%ERRORLEVEL%] == [0] (
    set _EXITCODE_=%ERRORLEVEL%
)
if defined _VENV_ACTIVE_ call "%_VENV_%\deactivate.bat"


goto :END
rem ----------------------------------------------------------------------------


rem   call :RESOLVE_PATH   WORKINGDIRPARENT   ".."
:RESOLVE_PATH
    set %1=%~dpfn2
goto:eof
rem ----------------------------------------------------------------------------


:END
::pause
popd
echo.ERRORLEVEL=%_EXITCODE_%
endlocal & set _EXITCODE_=%_EXITCODE_%
:: -call exit only in case of 
if not [%_EXITCODE_%]==[0] exit /b %_EXITCODE_%

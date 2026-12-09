@echo off
setlocal
set "atk_python=%LOCALAPPDATA%\ATK-FirmwareTools\pyocd\Scripts\python.exe"
if not exist "%atk_python%" set "atk_python=python"
if "%~1"=="" (
    "%atk_python%" -B "%~dp0fluxscope\atk_scope.py" wave
) else (
    "%atk_python%" -B "%~dp0fluxscope\atk_scope.py" %*
)
exit /b %errorlevel%

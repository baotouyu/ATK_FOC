@echo off
setlocal
set "gcc_bin=%LOCALAPPDATA%\ATK-FirmwareTools\xpack-arm-none-eabi-gcc-14.2.1-1.1\bin"
where arm-none-eabi-gcc.exe >nul 2>nul || set "PATH=%gcc_bin%;%PATH%"
for /f "delims=" %%M in ('where matlab.exe 2^>nul') do call :matlab_tools "%%M"

set "observer=EMF_PLL"
set "out=%~dp0build"
if "%~1"=="" goto configure
for %%V in (EMF_PLL SMO FLUX EKF HFI) do if /I "%~1"=="%%V" (
    set "observer=%%V"
    set "out=%~dp0build\%%V"
    goto configure
)
echo Usage: build.cmd [EMF_PLL^|SMO^|FLUX^|EKF^|HFI] 1>&2
exit /b 2
:configure
cmake -S "%~dp0." -B "%out%" -G Ninja "-DCMAKE_TOOLCHAIN_FILE=%~dp0arm-none-eabi.cmake" -DCMAKE_BUILD_TYPE=Debug "-DATK_OBSERVER=%observer%"
if errorlevel 1 exit /b %errorlevel%
cmake --build "%out%"
exit /b %errorlevel%

:matlab_tools
set "PATH=%PATH%;%~dp1win64\cmake\bin;%~dp1..\toolbox\shared\coder\ninja\win64"
exit /b 0

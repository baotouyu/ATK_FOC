@echo off
setlocal
set "gcc_bin=%LOCALAPPDATA%\ATK-FirmwareTools\xpack-arm-none-eabi-gcc-14.2.1-1.1\bin"
where arm-none-eabi-gcc.exe >nul 2>nul || set "PATH=%gcc_bin%;%PATH%"
for /f "delims=" %%M in ('where matlab.exe 2^>nul') do call :matlab_tools "%%M"

cmake -S "%~dp0." -B "%~dp0build" -G Ninja "-DCMAKE_TOOLCHAIN_FILE=%~dp0cmake/arm-none-eabi.cmake" -DCMAKE_BUILD_TYPE=Debug
if errorlevel 1 exit /b %errorlevel%
cmake --build "%~dp0build"
exit /b %errorlevel%

:matlab_tools
set "PATH=%PATH%;%~dp1win64\cmake\bin;%~dp1..\toolbox\shared\coder\ninja\win64"
exit /b 0

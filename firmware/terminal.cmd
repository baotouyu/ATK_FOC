@echo off
setlocal
title ATK FOC
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0monitor.ps1" -Terminal %*
if errorlevel 1 (
    pause
    exit /b 1
)

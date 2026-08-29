@echo off
setlocal EnableExtensions

set "SCRIPT=%~dp0build.ps1"
set "PWSH=pwsh.exe"

where.exe "%PWSH%" >nul 2>nul
if errorlevel 1 set "PWSH=powershell.exe"

if /i "%~1"=="--check" (
    "%PWSH%" -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%SCRIPT%" -Check
) else (
    "%PWSH%" -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%SCRIPT%" %*
)

exit /b %ERRORLEVEL%

@echo off
setlocal EnableExtensions DisableDelayedExpansion
rem Chilean Footballito - Windows PowerShell 5.1
powershell.exe -NoLogo -NoProfile -ExecutionPolicy RemoteSigned -File "%~dp0tools\build.ps1" %*
exit /b %errorlevel%

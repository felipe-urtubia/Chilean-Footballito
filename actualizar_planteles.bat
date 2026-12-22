@echo off
setlocal EnableExtensions DisableDelayedExpansion
set "PYTHON_EXE="
python.exe -B -c "import requests, bs4" >nul 2>&1
if not errorlevel 1 set "PYTHON_EXE=python.exe"
if not defined PYTHON_EXE for /d %%D in ("%LOCALAPPDATA%\Python\pythoncore-*") do (
    if not defined PYTHON_EXE if exist "%%~fD\python.exe" (
        "%%~fD\python.exe" -B -c "import requests, bs4" >nul 2>&1
        if not errorlevel 1 set "PYTHON_EXE=%%~fD\python.exe"
    )
)
if not defined PYTHON_EXE (
    echo Faltan dependencias. Usa python -m pip install requests beautifulsoup4
    exit /b 1
)
"%PYTHON_EXE%" -B "%~dp0scrape_transfermarkt.py" %*
exit /b %errorlevel%

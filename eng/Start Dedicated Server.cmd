@echo off
setlocal
cd /d "%~dp0"
rem A PowerShell 7 terminal passes its module path to this window. Windows PowerShell must use its own.
set "PSModulePath="
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -ExecutionPolicy Bypass -File "%~dp0Dedicated.ps1" -Action Menu
if errorlevel 1 pause

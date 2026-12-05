@echo off
setlocal
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0deploy-local.ps1" %*
set "rc=%errorlevel%"
if not "%rc%"=="0" echo Installation stopped with exit code %rc%.
pause
exit /b %rc%

@echo off
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0stop.ps1"
set "WEAVER_STOP_RESULT=%errorlevel%"
if not "%WEAVER_STOP_RESULT%"=="0" pause
exit /b %WEAVER_STOP_RESULT%

@echo off
setlocal
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0JakCraft.ps1" -Mode Minecraft %*
set "result=%ERRORLEVEL%"
if not defined JAKCRAFT_NO_PAUSE (
  echo Press any key to continue . . .
  pause >nul
)
exit /b %result%

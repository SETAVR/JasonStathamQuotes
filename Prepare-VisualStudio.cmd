@echo off
powershell.exe -NoProfile -File "%~dp0tools\prepare-vs.ps1" %*
if errorlevel 1 exit /b 1

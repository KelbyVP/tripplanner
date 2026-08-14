@echo off
REM Shortcut target. Keeps the exe directory as the working directory.
cd /d "%~dp0..\build"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0launch.ps1" %*

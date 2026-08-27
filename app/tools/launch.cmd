@echo off
REM Terminal dev only. Start Menu / taskbar must pin TripPlannerApp.exe — see repair-start-menu-shortcut.ps1.
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0launch.ps1" %*

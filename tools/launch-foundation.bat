@echo off
REM Launch TripPlanner PocketBase on SERVER-2019 (Tailscale 8091 only).
REM Superuser must already exist in pb_data (install-server.ps1 or superuser upsert).

set ROOT=Z:\Dad\Coding\TripPlanner\pb
set EXE=%ROOT%\pocketbase.exe
set DATA=%ROOT%\pb_data
set MIG=%ROOT%\pb_migrations
set HOOKS=%ROOT%\pb_hooks
set BIND=100.102.12.105:8091

if not exist "%EXE%" (
  echo missing %EXE%
  exit /b 1
)
if not exist "%DATA%" mkdir "%DATA%"

start "TripPlannerPB" /B "%EXE%" serve --http=%BIND% --dir="%DATA%" --migrationsDir="%MIG%" --hooksDir="%HOOKS%"
timeout /t 3 /nobreak >nul
curl -s http://100.102.12.105:8091/api/health
echo.
curl -s http://127.0.0.1:8090/api/health
echo.
netstat -ano | findstr LISTENING | findstr :809

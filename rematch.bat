@echo off
setlocal EnableDelayedExpansion
title Project Monolith - REMATCH
cd /d "%~dp0"

REM ===========================================================================
REM  Project Monolith Rematch  (quick restart after a match, same PC only)
REM  - Asks only for hero and skin; username, server IP, team and role stay
REM    as they are in config.json.
REM  - Closes the running server and client, starts the server again with the
REM    same server.json and arguments (server_args.txt, written by
REM    server_launcher.bat), waits until it listens on UDP port 7777, then
REM    starts the client.
REM
REM  PLACEMENT: next to the launchers in OrionGame\Binaries\Win64\
REM ===========================================================================

set "SERVEREXE=OrionClient-Win64-Shipping-Server.exe"
set "CLIENTEXE=OrionClient-Win64-Shipping.exe"
set "PORT=7777"
set "READY_TIMEOUT=180"

echo ============================================================
echo            PROJECT MONOLITH  -  REMATCH
echo ============================================================
echo.

if not exist "%~dp0%SERVEREXE%" (
    echo ERROR: %SERVEREXE% not found in this folder.
    pause
    exit /b 1
)
if not exist "%~dp0server.json" (
    echo ERROR: no server.json yet. Run server_launcher.bat once first.
    pause
    exit /b 1
)

REM --- 1) hero + skin (writes config.json, does not start the client) --------
call "%~dp0client_launcher.bat" quick
if errorlevel 1 (
    echo ERROR: client setup failed.
    pause
    exit /b 1
)

REM --- 2) close the old match ---------------------------------------------------
echo Closing the old client and server...
taskkill /f /im "%CLIENTEXE%" >nul 2>&1
taskkill /f /im "%SERVEREXE%" >nul 2>&1
powershell -NoProfile -Command "$t=0; while((Get-NetUDPEndpoint -LocalPort %PORT% -ErrorAction SilentlyContinue) -and $t -lt 30){Start-Sleep 1; $t++}"

REM --- 3) server with the same settings ----------------------------------------
set "SERVERARGS=-epicportal -log -windowed -ResX=640 -ResY=360"
if exist "%~dp0server_args.txt" set /p SERVERARGS=<"%~dp0server_args.txt"
echo server.json:
type "%~dp0server.json"
echo.
echo Starting server:  %SERVEREXE% !SERVERARGS!
start "" "%~dp0%SERVEREXE%" !SERVERARGS!

REM --- 4) wait until the server listens, then start the client ----------------
echo Waiting for the server to listen on port %PORT% (up to %READY_TIMEOUT% s)...
powershell -NoProfile -Command "$t=0; while(-not (Get-NetUDPEndpoint -LocalPort %PORT% -ErrorAction SilentlyContinue) -and $t -lt %READY_TIMEOUT%){Start-Sleep 2; $t+=2}; if($t -ge %READY_TIMEOUT%){exit 1}"
if errorlevel 1 (
    echo The server did not open port %PORT% in time. Check the server window,
    echo then start the client yourself with client_launcher.bat.
    pause
    exit /b 1
)
timeout /t 3 /nobreak >nul

echo Server is up. Starting client...
start "" "%~dp0%CLIENTEXE%" -epicportal -log
echo Done. Press F1 / F9 in the game as usual unless auto start is on in server.json.
timeout /t 5 >nul
endlocal
exit /b 0

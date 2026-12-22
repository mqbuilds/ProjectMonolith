@echo off
setlocal EnableDelayedExpansion
title Project Monolith - SERVER Launcher
cd /d "%~dp0"

REM ===========================================================================
REM  Project Monolith Server Launcher  (with input validation)
REM  - Builds/edits server.json (read by Server DLL on F1 and F4 press)
REM  - Launches: OrionClient-Win64-Shipping-Server.exe -epicportal -log
REM              -windowed -ResX=640 -ResY=360  (window hidden by the DLL)
REM
REM  PLACEMENT: copy this .bat next to OrionClient-Win64-Shipping-Server.exe
REM
REM  Note: boss_periodic_log_interval_sec is fixed at 60.0 (not editable here).
REM  Note: net_client_rate = upload budget per player, see step 5 (default 50000).
REM        Asked in full only once; later starts just offer keep / change.
REM ===========================================================================

set "SCONFIG=%~dp0server.json"
set "SERVEREXE=OrionClient-Win64-Shipping-Server.exe"

echo ============================================================
echo            PROJECT MONOLITH  -  SERVER LAUNCHER
echo ============================================================
echo.
echo  INPUT FORMAT NOTES:
echo   - Menu choices: type the number shown, then press Enter.
echo   - Multipliers: a number using a DOT, e.g. 2.5 or 0.55
echo                  (NO comma, no letters). Empty = use default.
echo ============================================================
echo.

REM ---------------------------------------------------------------------------
REM  1) BUFF PATCH MASTER SWITCH
REM ---------------------------------------------------------------------------
:askBuff
set "BPCHOICE="
set /p "BPCHOICE=Bot Buff Patch  [1] ENABLE  [2] DISABLE  : "
if "!BPCHOICE!"=="1" ( set "ENABLEBUFF=true"  & goto buffSet )
if "!BPCHOICE!"=="2" ( set "ENABLEBUFF=false" & goto buffSet )
echo   ^>^> Invalid choice. Enter 1 or 2.
goto askBuff
:buffSet

set "ENEMYMULT=2.5"
set "FRIENDLYMULT=2.0"

if "!ENABLEBUFF!"=="true" goto askEnemy
echo  -^> Buff patch DISABLED
goto buffDone

:askEnemy
set "IN_E="
set /p "IN_E=Enemy buff multiplier   (Bot.Buff.*  - Enter=default 1.0): "
if not defined IN_E ( set "ENEMYMULT=2.5" & goto askFriendly )
call :ValidDecimal "!IN_E!"
if "!ERR!"=="1" (
    echo   ^>^> Invalid number. Use digits and one dot, e.g. 1.5
    goto askEnemy
)
set "ENEMYMULT=!IN_E!"
:askFriendly
set "IN_F="
set /p "IN_F=Friendly buff multiplier (Bot.Friendly.Buff.* - Enter=default 1.0): "
if not defined IN_F ( set "FRIENDLYMULT=2.0" & goto friendlyShow )
call :ValidDecimal "!IN_F!"
if "!ERR!"=="1" (
    echo   ^>^> Invalid number. Use digits and one dot, e.g. 2.0
    goto askFriendly
)
set "FRIENDLYMULT=!IN_F!"
:friendlyShow
echo  -^> Buff patch ENABLED  enemy=!ENEMYMULT!  friendly=!FRIENDLYMULT!
:buffDone
echo.

REM ---------------------------------------------------------------------------
REM  2) PER-TEAM DIFFICULTY
REM ---------------------------------------------------------------------------
set "DIF[1]=introductory"
set "DIF[2]=easy"
set "DIF[3]=intermediate"
set "DIF[4]=experienced"
set "DIF[5]=veteran"
set "DIF[6]=custom"

echo Difficulty values:
echo   [1] introductory   [2] easy          [3] intermediate
echo   [4] experienced    [5] veteran       [6] custom
echo.
:askBlue
set "BD="
set /p "BD=RED team difficulty (1-6, Enter=5 veteran): "
if not defined BD set "BD=5"
set "BLUEDIFF=!DIF[%BD%]!"
if "!BLUEDIFF!"=="" (
    echo   ^>^> Invalid. Enter a number from 1 to 6.
    goto askBlue
)
:askRed
set "RD="
set /p "RD=BLUE  team difficulty (1-6, Enter=5 veteran): "
if not defined RD set "RD=5"
set "REDDIFF=!DIF[%RD%]!"
if "!REDDIFF!"=="" (
    echo   ^>^> Invalid. Enter a number from 1 to 6.
    goto askRed
)
echo  -^> Blue: !BLUEDIFF!   Red: !REDDIFF!
echo.

REM ---------------------------------------------------------------------------
REM  3) BOSS STAT MODIFICATION  (master switch enable_boss_mod)
REM     No  -> enable_boss_mod=false : boss stays 100%% vanilla
REM            (HealthRegen + Attack + MaxHealth ALL untouched)
REM     Yes -> enable_boss_mod=true  : ask MaxHP and Attack multipliers
REM
REM  boss_stat_epsilon is an internal change-detection threshold (NOT a
REM  gameplay value, see ai_documentation.txt) - always written as the
REM  documented safe default 0.5, never prompted here.
REM ---------------------------------------------------------------------------
set "BEPS=0.5"
set "BMAXHP=1.0"
set "BATTACK=1.0"
set "BREGEN=0.5"
set "ENABLEBOSS=false"

:askBoss
set "BOSSCHOICE="
set /p "BOSSCHOICE=Modify boss stats?  [1] No (boss completely vanilla)  [2] Yes (custom)  : "
if "!BOSSCHOICE!"=="1" goto bossOK
if not "!BOSSCHOICE!"=="2" (
    echo   ^>^> Invalid choice. Enter 1 or 2.
    goto askBoss
)
set "ENABLEBOSS=true"
echo.
:askHP
set "IN_HP="
set /p "IN_HP=Boss MaxHP multiplier   (e.g. 0.5 = half HP, Enter=default 1.0): "
if not defined IN_HP ( set "BMAXHP=0.5" & goto hpOK )
call :ValidDecimal "!IN_HP!"
if "!ERR!"=="1" ( echo   ^>^> Invalid number. Use e.g. 0.5 & goto askHP )
set "BMAXHP=!IN_HP!"
:hpOK
:askAT
set "IN_AT="
set /p "IN_AT=Boss Attack multiplier  (e.g. 0.55, Enter=default 1.0): "
if not defined IN_AT ( set "BATTACK=0.55" & goto atOK )
call :ValidDecimal "!IN_AT!"
if "!ERR!"=="1" ( echo   ^>^> Invalid number. Use e.g. 0.55 & goto askAT )
set "BATTACK=!IN_AT!"
:atOK
:askRG
set "IN_RG="
set /p "IN_RG=Boss HealthRegen mult   (0.01-0.59, e.g. 0.5 = half regen, Enter=default 1.0): "
if not defined IN_RG ( set "BREGEN=0.5" & goto rgOK )
call :ValidDecimal "!IN_RG!"
if "!ERR!"=="1" ( echo   ^>^> Invalid number. Use e.g. 0.5 & goto askRG )
call :LeqHalf "!IN_RG!"
if "!ERR!"=="1" (
    echo   ^>^> Out of range. Must be 0.01-0.59 ^(kept below engine threshold^).
    goto askRG
)
set "BREGEN=!IN_RG!"
:rgOK
echo  -^> Boss-Mod ENABLED  maxhp=!BMAXHP!  attack=!BATTACK!  regen=!BREGEN!
:bossOK
if "!ENABLEBOSS!"=="false" echo  -^> Boss-Mod DISABLED (boss stays vanilla)
echo.

REM ---------------------------------------------------------------------------
REM  4) BOT MOVE-SPEED BUFF  (enable_bot_speed_buff)
REM     No  -> false : bots use native move speed
REM     Yes -> true  : ALL bots get a fixed ~1.49x move-speed boost (applied as a
REM            GE_Buff_Dragon_MoveSpeed instance; the real dragon mini-boss stays
REM            UNTOUCHED; composes fairly with combat-slows). Factor is NOT
REM            tunable - on/off only.
REM ---------------------------------------------------------------------------
set "ENABLESPEED=false"
:askSpeed
set "SPEEDCHOICE="
set /p "SPEEDCHOICE=Bot move-speed boost (fixed ~1.49x)?  [1] ENABLE  [2] DISABLE  : "
if "!SPEEDCHOICE!"=="1" ( set "ENABLESPEED=true"  & goto speedSet )
if "!SPEEDCHOICE!"=="2" ( set "ENABLESPEED=false" & goto speedSet )
echo   ^>^> Invalid choice. Enter 1 or 2.
goto askSpeed
:speedSet
if "!ENABLESPEED!"=="true" ( echo  -^> Bot speed boost ENABLED ^(~1.49x^) ) else ( echo  -^> Bot speed boost DISABLED ^(native^) )
echo.

REM ---------------------------------------------------------------------------
REM  5) NETWORK UPLOAD BUDGET PER PLAYER  (net_client_rate, bytes per second)
REM     The server sends game updates to every other player through the
REM     host's internet UPLOAD. This caps how much it may send to each player
REM     per second. 50000 is the tested default (latency fix 2026-10-26).
REM     If server.json already holds a valid value, only ask keep / change.
REM ---------------------------------------------------------------------------
set "NETRATE=50000"
set "CURNET="
if exist "%SCONFIG%" for /f "tokens=2 delims=:, " %%A in ('findstr /c:"net_client_rate" "%SCONFIG%"') do set "CURNET=%%A"
if defined CURNET (
    call :ValidRate "!CURNET!"
    if "!ERR!"=="1" set "CURNET="
)
if not defined CURNET goto netExplain

:askKeepNet
set "NETCHOICE="
echo NETWORK: current upload budget per player = !CURNET! bytes/s
set /p "NETCHOICE=Keep this value?  [1] KEEP  [2] CHANGE  (Enter=keep): "
if not defined NETCHOICE set "NETCHOICE=1"
if "!NETCHOICE!"=="1" ( set "NETRATE=!CURNET!" & goto netOK )
if "!NETCHOICE!"=="2" ( echo. & goto netExplain )
echo   ^>^> Invalid choice. Enter 1 or 2.
goto askKeepNet

:netExplain
echo ------------------------------------------------------------
echo  NETWORK: upload budget per player  ^(bytes per second^)
echo ------------------------------------------------------------
echo  The server sends game updates to every other player through
echo  YOUR internet UPLOAD. This value caps how much it may send to
echo  each player per second.
echo   - Too high for your line: lag spikes for EVERYONE.
echo   - Too low: players jump back in big team fights.
echo.
echo  Check your UPLOAD speed ^(not download^) with any speed test.
echo  Upload needed = value x players connected to you ^(up to 9^).
echo.
echo    Your upload        Recommended value
echo    under 5 Mbit/s      30000   ^(about  2.2 Mbit/s with 9 players^)
echo    5 - 10 Mbit/s       50000   ^(about  3.6 Mbit/s with 9 players^)  DEFAULT
echo    10 - 25 Mbit/s     100000   ^(about  7.2 Mbit/s with 9 players^)
echo    over 25 Mbit/s     200000   ^(about 14.4 Mbit/s with 9 players^)
echo.
echo  50000 is tested and recommended. The other values are untested.
echo  Allowed range: 10000 - 10000000.
echo.
:askNet
set "IN_NET="
set /p "IN_NET=Upload budget per player (Enter=default 50000): "
if not defined IN_NET ( set "NETRATE=50000" & goto netOK )
call :ValidRate "!IN_NET!"
if "!ERR!"=="1" (
    echo   ^>^> Invalid. Enter a whole number from 10000 to 10000000, e.g. 50000
    goto askNet
)
set "NETRATE=!IN_NET!"
:netOK
echo  -^> Upload budget per player: !NETRATE! bytes/s
echo.

REM ---------------------------------------------------------------------------
REM  6) UNATTENDED MATCH START  (auto_start_*, auto_fill_bots)
REM     Off (default): you press F1 and F9 yourself, as before.
REM ---------------------------------------------------------------------------
set "AUTOSTART=false"
set "AUTOMIN=1"
set "AUTOWAIT=300"
set "AUTOFILL=true"
set "AUTODELAY=15"

:askAuto
set "AUTOCHOICE="
set /p "AUTOCHOICE=Start the match automatically?  [1] NO (press F1/F9)  [2] YES  (Enter=no): "
if not defined AUTOCHOICE goto autoOK
if "!AUTOCHOICE!"=="1" goto autoOK
if not "!AUTOCHOICE!"=="2" (
    echo   ^>^> Invalid choice. Enter 1 or 2.
    goto askAuto
)
set "AUTOSTART=true"

:askAutoMin
set "IN_AM="
set /p "IN_AM=Players to wait for (0-10, Enter=1): "
if not defined IN_AM goto autoMinOK
call :ValidInt "!IN_AM!" 10
if "!ERR!"=="1" ( echo   ^>^> Invalid. Enter a whole number from 0 to 10. & goto askAutoMin )
set "AUTOMIN=!IN_AM!"
:autoMinOK

:askAutoWait
set "IN_AW="
set /p "IN_AW=Start anyway after how many seconds (0 = never, Enter=300): "
if not defined IN_AW goto autoWaitOK
call :ValidInt "!IN_AW!" 86400
if "!ERR!"=="1" ( echo   ^>^> Invalid. Enter a whole number from 0 to 86400. & goto askAutoWait )
set "AUTOWAIT=!IN_AW!"
:autoWaitOK

:askAutoFill
set "IN_FILL="
set /p "IN_FILL=Fill free slots with bots?  [1] YES  [2] NO  (Enter=yes): "
if not defined IN_FILL goto autoFillOK
if "!IN_FILL!"=="1" goto autoFillOK
if not "!IN_FILL!"=="2" (
    echo   ^>^> Invalid choice. Enter 1 or 2.
    goto askAutoFill
)
set "AUTOFILL=false"
:autoFillOK
:autoOK
echo  -^> Automatic start: !AUTOSTART!
echo.

REM ---------------------------------------------------------------------------
REM  7) RUN WITHOUT RENDERING  (launch flags, not stored in server.json)
REM     Off (default): the server opens a game window, as before.
REM ---------------------------------------------------------------------------
set "HEADLESSARGS="

:askHeadless
set "HLCHOICE="
set /p "HLCHOICE=Run without rendering, for a VPS?  [1] NO  [2] YES  (Enter=no): "
if not defined HLCHOICE goto headlessOK
if "!HLCHOICE!"=="1" goto headlessOK
if not "!HLCHOICE!"=="2" (
    echo   ^>^> Invalid choice. Enter 1 or 2.
    goto askHeadless
)
set "HEADLESSARGS=-nullrhi -nosound -unattended"
:headlessOK
if defined HEADLESSARGS ( echo  -^> Rendering: OFF ) else ( echo  -^> Rendering: ON )
echo.

REM ---------------------------------------------------------------------------
REM  WRITE server.json   (periodic log interval fixed at 60.0)
REM ---------------------------------------------------------------------------
(
echo {
echo     "enable_buff_patch":              !ENABLEBUFF!,
echo     "enemy_buff_multiplier":          !ENEMYMULT!,
echo     "friendly_buff_multiplier":       !FRIENDLYMULT!,
echo     "enable_bot_speed_buff":          !ENABLESPEED!,
echo     "blue_team_difficulty":           "!BLUEDIFF!",
echo     "red_team_difficulty":            "!REDDIFF!",
echo     "enable_boss_mod":                !ENABLEBOSS!,
echo     "boss_regen_mult":                !BREGEN!,
echo     "boss_maxhp_mult":                !BMAXHP!,
echo     "boss_attack_mult":               !BATTACK!,
echo     "boss_stat_epsilon":              !BEPS!,
echo     "net_client_rate":                !NETRATE!,
echo     "auto_start_enabled":             !AUTOSTART!,
echo     "auto_start_min_players":         !AUTOMIN!,
echo     "auto_start_max_wait_sec":        !AUTOWAIT!,
echo     "auto_fill_bots":                 !AUTOFILL!,
echo     "auto_start_delay_sec":           !AUTODELAY!,
echo     "hide_window":                    true,
echo     "boss_periodic_log_interval_sec": 60.0
echo }
) > "%SCONFIG%"

echo ============================================================
echo  server.json written:
type "%SCONFIG%"
echo.
echo ============================================================
echo.

REM The server opens a game window even with -nullrhi. Windowed and small, it
REM cannot take exclusive fullscreen from a client on the same PC (no flicker),
REM and the DLL hides it (hide_window).
set "SERVERARGS=-epicportal -log -windowed -ResX=640 -ResY=360 !HEADLESSARGS!"

REM rematch.bat starts the server again with these same arguments.
> "%~dp0server_args.txt" echo !SERVERARGS!

if not exist "%~dp0%SERVEREXE%" (
    echo WARNING: %SERVEREXE% not found in this folder.
    echo Place this .bat next to the server executable.
    echo.
    pause
    exit /b 1
)

echo Launching server...
start "" "%~dp0%SERVEREXE%" !SERVERARGS!
echo Done.
timeout /t 3 >nul
endlocal
exit /b 0

REM ===========================================================================
REM  SUBROUTINES
REM ===========================================================================
:ValidDecimal
REM  %~1 = candidate ; ERR=0 if positive integer or decimal (dot), else ERR=1
set "_v=%~1"
echo(%_v%| findstr /r /c:"^[0-9][0-9]*$" /c:"^[0-9][0-9]*\.[0-9][0-9]*$" >nul
if errorlevel 1 ( set "ERR=1" ) else ( set "ERR=0" )
goto :eof

:ValidInt
REM  %~1 = candidate, %~2 = maximum ; ERR=0 only for a whole number 0 .. maximum.
REM  No leading zero (cmd would read it as octal), max 5 digits (no overflow).
set "_v=%~1"
set "ERR=1"
echo(%_v%| findstr /r /c:"^0$" /c:"^[1-9][0-9]*$" >nul
if errorlevel 1 goto :eof
if not "%_v:~5%"=="" goto :eof
if %_v% GTR %~2 goto :eof
set "ERR=0"
goto :eof

:LeqHalf
REM  %~1 = candidate ; ERR=0 only if value is within 0.01 .. 0.59 inclusive.
REM  Enforces the boss_regen_mult rule (must stay below the Fang engine
REM  threshold: 50 * mult < 30  ->  mult < 0.6). Pattern-based, exact.
REM  Accepts: 0.01-0.09 , 0.1-0.5 , 0.10-0.59 . Rejects 0, 0.0, >=0.6, 1+, etc.
set "_v=%~1"
echo(%_v%| findstr /r /c:"^0\.0[1-9]$" /c:"^0\.[1-5]$" /c:"^0\.[1-5][0-9]$" >nul
if errorlevel 1 ( set "ERR=1" ) else ( set "ERR=0" )
goto :eof

:ValidRate
REM  %~1 = candidate ; ERR=0 only for a whole number 10000 .. 10000000.
REM  No leading zero (cmd would read it as octal), max 8 digits (no overflow).
set "_v=%~1"
set "ERR=1"
echo(%_v%| findstr /r /c:"^[1-9][0-9]*$" >nul
if errorlevel 1 goto :eof
if not "%_v:~8%"=="" goto :eof
if %_v% LSS 10000 goto :eof
if %_v% GTR 10000000 goto :eof
set "ERR=0"
goto :eof

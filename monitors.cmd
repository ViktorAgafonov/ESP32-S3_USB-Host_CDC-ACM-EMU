@echo off
REM ============================================================
REM  Открыть 2 новых окна PowerShell: монитор host + монитор emu
REM
REM  Использование:
REM      monitors.cmd                       (порты из env.cmd)
REM      monitors.cmd COM14 COM19           (host, emu)
REM ============================================================
setlocal

call "%~dp0env.cmd"

REM опциональные аргументы переопределяют порты
if not "%~1"=="" set "PORT_HOST=%~1"
if not "%~2"=="" set "PORT_EMU=%~2"

echo Открываю 2 окна монитора:
echo   host : %PORT_HOST%
echo   emu  : %PORT_EMU%

start "monitor host (%PORT_HOST%)" cmd /k "%~dp0monitor_host.cmd" %PORT_HOST%
start "monitor emu  (%PORT_EMU%)"  cmd /k "%~dp0monitor_emu.cmd"  %PORT_EMU%

endlocal

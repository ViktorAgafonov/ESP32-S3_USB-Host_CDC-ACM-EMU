@echo off
REM ============================================================
REM  Монитор логов ESP32-S3 через COM-порт
REM ============================================================
REM  Запуск:
REM    monitor.cmd          -- COM14 по умолчанию
REM    monitor.cmd COM7     -- другой порт
REM
REM  Выход из монитора:  Ctrl+]
REM ============================================================

call "%~dp0env.cmd"
set "PORT=%PORT_HOST%"
if not "%~1"=="" set "PORT=%~1"

pushd "%~dp0\ESP32-S3-DATAMAN"

if not exist "%IDF_DIR%\export.ps1" (
    echo [ERROR] Не найден %IDF_DIR%\export.ps1
    popd
    exit /b 1
)

echo Монитор %PORT% (Ctrl+] для выхода) ...
echo ------------------------------------------------------------
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
    "& { . '%IDF_DIR%\export.ps1'; idf.py -p %PORT% monitor }"

popd

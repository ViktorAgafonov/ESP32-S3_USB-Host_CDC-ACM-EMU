@echo off
REM ============================================================
REM  Прошивка ESP32-S3 (barcode_detector) + запуск монитора
REM ============================================================
REM  Что делает скрипт:
REM    1. Активирует окружение ESP-IDF
REM    2. Прошивает плату через указанный COM-порт
REM    3. Открывает монитор логов (Ctrl+] для выхода)
REM
REM  Запуск:
REM    flash.cmd              -- использует COM по умолчанию (см. ниже)
REM    flash.cmd COM7         -- прошивка через COM7
REM    flash.cmd COM7 noreset -- без hard reset после прошивки
REM ============================================================

REM --- Общие переменные окружения (IDF_DIR, PORT_HOST и т.п.) ---
call "%~dp0env.cmd"

REM --- COM-порт по умолчанию.
REM     Если при запуске скрипта порт указан первым аргументом -- он перекроет.
REM     Посмотреть доступные порты:  mode    или    "Диспетчер устройств -> Порты (COM и LPT)"
set "PORT=%PORT_HOST%"
if not "%~1"=="" set "PORT=%~1"

pushd "%~dp0\ESP32-S3-DATAMAN"

if not exist "%IDF_DIR%\export.ps1" (
    echo [ERROR] Не найден %IDF_DIR%\export.ps1
    echo         Проверь переменную IDF_DIR в начале flash.cmd.
    goto :fail
)

if not exist "build\barcode_detector.bin" (
    echo [ERROR] ESP32-S3-DATAMAN\build\barcode_detector.bin не найден.
    echo         Сначала запусти build_host.cmd.
    goto :fail
)

echo.
echo [1/2] Прошивка платы через %PORT% ...
echo ------------------------------------------------------------
REM idf.py flash сам сбрасывает плату в bootloader через DTR/RTS
REM (для плат с UART-мостом CP210x / CH343 / FTDI).
REM Если на плате нет авто-reset -- зажми BOOT, кратко нажми RESET,
REM отпусти BOOT, и только потом запускай flash.
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
    "& { . '%IDF_DIR%\export.ps1'; if ($LASTEXITCODE -ne 0) { exit 1 }; idf.py -p %PORT% flash; exit $LASTEXITCODE }"
if errorlevel 1 goto :fail

echo.
echo [2/2] Запуск монитора (Ctrl+] для выхода) ...
echo ------------------------------------------------------------
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
    "& { . '%IDF_DIR%\export.ps1'; idf.py -p %PORT% monitor }"

popd
exit /b 0

:fail
echo.
echo ============================================================
echo  FLASH FAILED
echo ------------------------------------------------------------
echo  Возможные причины:
echo.
echo   * "could not open port 'COMxx'"  /  "Access is denied"
echo     -- порт занят другой программой (открытый монитор,
echo        PuTTY, Arduino Serial Monitor и т.п.). Закрой её.
echo.
echo   * "Failed to connect to ESP32-S3: No serial data received"
echo     -- плата не переходит в bootloader. Варианты:
echo        1) Зажми BOOT, кратко нажми RESET, отпусти BOOT,
echo           запусти flash.cmd снова.
echo        2) Плохой USB-кабель (бывает "только питание", без data).
echo        3) Не тот COM-порт. На плате ESP32-S3-USB-OTG прошивать
echo           надо через UART-порт платы (CP210x/CH343),
echo           а НЕ через USB-OTG разъём.
echo.
echo   * "Chip is ESP32-S3 but expected esp32"
echo     -- sdkconfig собран под другой чип. Удали папку build
echo        и пересобери:  rmdir /s /q build  ^&^&  build_host.cmd
echo.
echo   * Неверный COM-порт
echo     -- посмотри в Диспетчере устройств -> Порты (COM и LPT),
echo        либо командой: mode
echo        Запуск:  flash.cmd COM7
echo.
echo   * "A fatal error occurred: ... MD5 of file does not match"
echo     -- повторная попытка обычно помогает. Если стабильно
echo        повторяется -- снизь скорость флеша в sdkconfig
echo        (Serial flasher config -> baud rate).
echo ============================================================
popd
exit /b 1

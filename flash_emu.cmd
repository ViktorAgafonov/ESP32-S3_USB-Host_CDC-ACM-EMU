@echo off
REM ============================================================
REM  Прошивка scanner_emu + монитор
REM  ВАЖНО: COM-порт второй платы отличается от host-платы!
REM         Посмотри в Диспетчере устройств.
REM
REM  Запуск: flash.cmd COM15
REM ============================================================
call "%~dp0env.cmd"
set "PORT=%PORT_EMU%"
if not "%~1"=="" set "PORT=%~1"

pushd "%~dp0\ESP32-S3-SCANNER-EMU"

if not exist "build\scanner_emu.bin" (
    echo [ERROR] ESP32-S3-SCANNER-EMU\build\scanner_emu.bin не найден. Сначала build_emu.cmd.
    popd & exit /b 1
)

echo Flash через %PORT% ...
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
    "& { . '%IDF_DIR%\export.ps1'; idf.py -p %PORT% flash; exit $LASTEXITCODE }"
if errorlevel 1 goto :fail

echo Монитор ... (Ctrl+] для выхода)
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
    "& { . '%IDF_DIR%\export.ps1'; idf.py -p %PORT% monitor }"

popd & exit /b 0

:fail
echo.
echo FLASH FAILED. Проверь порт, свободен ли он, BOOT/RESET на плате.
popd & exit /b 1

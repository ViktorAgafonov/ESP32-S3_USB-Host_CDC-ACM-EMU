@echo off
REM ============================================================
REM  menuconfig для ESP32-S3-SCANNER-EMU (scanner_emu)
REM ============================================================
call "%~dp0env.cmd"
pushd "%~dp0\ESP32-S3-SCANNER-EMU"

if not exist "%IDF_DIR%\export.ps1" (
    echo [ERROR] Не найден %IDF_DIR%\export.ps1
    popd & exit /b 1
)

powershell -NoProfile -ExecutionPolicy Bypass -Command ^
    "& { . '%IDF_DIR%\export.ps1'; idf.py menuconfig; exit $LASTEXITCODE }"

popd

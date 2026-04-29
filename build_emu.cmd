@echo off
REM ============================================================
REM  Сборка scanner_emu (ESP32-S3 как USB CDC-ACM устройство)
REM ============================================================
call "%~dp0env.cmd"
pushd "%~dp0\ESP32-S3-SCANNER-EMU"

if not exist "%IDF_DIR%\export.ps1" (
    echo [ERROR] Не найден %IDF_DIR%\export.ps1
    popd & exit /b 1
)

echo [1/2] set-target esp32s3 ...
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
    "& { . '%IDF_DIR%\export.ps1'; idf.py set-target esp32s3; exit $LASTEXITCODE }"
if errorlevel 1 goto :fail

echo [2/2] idf.py build ...
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
    "& { . '%IDF_DIR%\export.ps1'; idf.py build; exit $LASTEXITCODE }"
if errorlevel 1 goto :fail

echo.
echo ============================================================
echo  BUILD OK (scanner_emu)
echo ============================================================
popd & exit /b 0

:fail
echo.
echo ============================================================
echo  BUILD FAILED
echo ------------------------------------------------------------
echo  Возможные причины:
echo   * Не установлен esp_tinyusb -- будет подтянут автоматически,
echo     требуется интернет. Проверь проки/VPN.
echo   * Target не esp32s3 -- TinyUSB device требует USB-OTG,
echo     поддерживается на S2/S3/C3(limited).
echo   * Несовместимая версия esp_tinyusb с IDF 6.0 -- поменяй в
echo     main\idf_component.yml:  espressif/esp_tinyusb: "^1.7.0"
echo ============================================================
popd & exit /b 1

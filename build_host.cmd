@echo off
REM ============================================================
REM  Сборка проекта ESP32-S3-DATAMAN (barcode_detector)
REM ============================================================
REM  Что делает скрипт:
REM    1. Активирует окружение ESP-IDF (export.ps1)
REM    2. Выставляет target = esp32s3 (если ещё не выставлен)
REM    3. Запускает idf.py build
REM
REM  Запуск:  просто двойной клик по build.cmd
REM          либо из cmd/PowerShell в корне проекта:  build.cmd
REM ============================================================

REM --- Общие переменные окружения (IDF_DIR и т.п.) ---
call "%~dp0env.cmd"

REM --- Рабочая директория = директория, где лежит этот .cmd ---
pushd "%~dp0\ESP32-S3-DATAMAN"

echo.
echo [1/3] Активация ESP-IDF из %IDF_DIR% ...
echo ------------------------------------------------------------
REM Вызываем export.ps1 через powershell. ExecutionPolicy Bypass
REM нужен, если политика запрещает выполнение .ps1 (типичная ошибка
REM "выполнение сценариев отключено в этой системе").
REM После export.ps1 запускаем idf.py в ТОМ ЖЕ процессе powershell,
REM иначе переменные окружения (IDF_PATH, PATH, venv) потеряются.

REM --- Проверка существования export.ps1 ---
if not exist "%IDF_DIR%\export.ps1" (
    echo [ERROR] Не найден %IDF_DIR%\export.ps1
    echo         Проверь переменную IDF_DIR в начале build.cmd.
    goto :fail
)

echo.
echo [2/3] Выставление target = esp32s3 (если нужно) ...
echo ------------------------------------------------------------
REM set-target пересоздаёт sdkconfig. Если sdkconfig уже существует
REM и собран под esp32s3 — этот шаг можно пропустить, но повторный
REM вызов безвреден, только медленнее на несколько секунд.
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
    "& { . '%IDF_DIR%\export.ps1'; if ($LASTEXITCODE -ne 0) { exit 1 }; idf.py set-target esp32s3; exit $LASTEXITCODE }"
if errorlevel 1 goto :fail

echo.
echo [3/3] Сборка проекта (idf.py build) ...
echo ------------------------------------------------------------
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
    "& { . '%IDF_DIR%\export.ps1'; if ($LASTEXITCODE -ne 0) { exit 1 }; idf.py build; exit $LASTEXITCODE }"
if errorlevel 1 goto :fail

echo.
echo ============================================================
echo  BUILD OK
echo  Бинарники:  ESP32-S3-DATAMAN\build\barcode_detector.bin
echo              ESP32-S3-DATAMAN\build\bootloader\bootloader.bin
echo              ESP32-S3-DATAMAN\build\partition_table\partition-table.bin
echo ============================================================
popd
exit /b 0

:fail
echo.
echo ============================================================
echo  BUILD FAILED
echo ------------------------------------------------------------
echo  Возможные причины и что проверить:
echo.
echo   * "export.ps1 ... выполнение сценариев отключено"
echo     -- разово политика уже обходится через -ExecutionPolicy Bypass,
echo        но если всё равно ругается, выполни в PowerShell один раз:
echo        Set-ExecutionPolicy -Scope CurrentUser RemoteSigned
echo.
echo   * "ESP-IDF Python virtual environment not found"
echo     -- не выполнен install. Запусти один раз:
echo        %IDF_DIR%\install.ps1 esp32s3
echo.
echo   * Ошибки компиляции (cdc_acm_host_*, usb_host_*)
echo     -- проверь, что main\idf_component.yml присутствует
echo        и есть папка managed_components\espressif__usb_host_cdc_acm
echo        (скачивается автоматически при idf.py reconfigure / build)
echo.
echo   * Нет интернета -- Component Manager не скачает зависимости.
echo     Проверь прокси / VPN.
echo.
echo   * Другие ошибки компиляции -- смотри вывод выше и файл
echo     build\log\idf_py_stderr_output_*.log
echo ============================================================
popd
exit /b 1

@echo off
REM ============================================================
REM  Общие переменные окружения для всех build/flash/monitor
REM  скриптов. Подключается через: call "<путь>\env.cmd"
REM ============================================================
REM  Переменные можно переопределить до вызова скрипта, например:
REM     set IDF_DIR=C:\esp\v5.4\esp-idf
REM     build_host.cmd
REM ------------------------------------------------------------

REM --- Путь к ESP-IDF ---
if not defined IDF_DIR set "IDF_DIR=C:\esp\v6.0.1\esp-idf"

REM --- COM-порты по умолчанию (можно переопределить аргументом скрипта) ---
if not defined PORT_HOST set "PORT_HOST=COM14"
if not defined PORT_EMU  set "PORT_EMU=COM18"

exit /b 0

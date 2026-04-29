@echo off
call "%~dp0env.cmd"
set "PORT=%PORT_EMU%"
if not "%~1"=="" set "PORT=%~1"

pushd "%~dp0\ESP32-S3-SCANNER-EMU"
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
    "& { . '%IDF_DIR%\export.ps1'; idf.py -p %PORT% monitor }"
popd

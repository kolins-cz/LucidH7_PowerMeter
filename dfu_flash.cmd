@echo off
setlocal

set BIN=build\Power_meter.bin
set SERIAL=200364500000

echo.
echo  TBS LUCID H7 - DFU Flash
echo  ========================
echo  Firmware : %BIN%
echo  Serial   : %SERIAL%
echo.

if not exist "%BIN%" (
    echo ERROR: %BIN% not found. Run 'make' first.
    pause
    exit /b 1
)

dfu-util -a 0 -s 0x08000000:leave -S %SERIAL% -D %BIN%

if %ERRORLEVEL% neq 0 (
    echo.
    echo ERROR: dfu-util failed ^(exit code %ERRORLEVEL%^).
    echo Make sure the board is in DFU mode ^(hold BOOT0 + press Reset^).
    pause
    exit /b %ERRORLEVEL%
)

echo.
echo Flash complete. Board is restarting.
pause

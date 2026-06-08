# Power Meter Firmware

STM32H743 firmware for the **TBS LUCID H7** flight controller repurposed as a
high-current power meter (Range Extender project).

## Hardware

| Item | Detail |
|---|---|
| MCU | STM32H743VIHx (TFBGA100), 64 MHz HSI |
| Current sensor | INA228 on I2C-2, address 0x45 (A0 high) |
| Shunt | 200 µΩ, ±200 A full-scale, ADCRANGE=1 |
| Display | 76×284 ST7789 LCD via SPI3, LVGL v9 |
| USB | USB CDC (Virtual COM port) for telemetry and firmware update |

## Display layout

```
┌──────────────────────────────────────┐
│  48.86V        │  +1234W             │
│  +25.5A        │                     │
└──────────────────────────────────────┘
```

Font: Montserrat 36. Updated at 10 Hz.

## Building

```powershell
# Windows — reload PATH first if arm-none-eabi-gcc is not found
$env:Path = [System.Environment]::GetEnvironmentVariable("Path","Machine") + ";" +
            [System.Environment]::GetEnvironmentVariable("Path","User")

make -j8
```

Clean:
```powershell
Remove-Item -Recurse -Force build
```

## Flashing

### Automated (firmware running, USB CDC connected)

```powershell
python flash.py COM50     # sends "bl", waits for DFU, flashes
```

### Manual (board in DFU mode via BOOT0 + Reset)

```powershell
.\dfu_flash.cmd
```

> The `-S 200364500000` serial number flag targets the STM32 specifically to
> avoid ambiguity when a camera DFU device is also connected.

## Serial telemetry

Open any serial terminal on the CDC port (e.g. COM50, 115200 baud).

- Every **1 s**: `V=48.86 I=+25.5 P=+1247`
- Every **5 s**: I2C bus scan + INA228 MANUFACTURER_ID check

## Software DFU trigger

Send the two-byte string `bl` to the CDC port.  The firmware writes a reset
reason to RTC backup register 3 and calls `NVIC_SystemReset()`.  The
three-stage boot sequence (modelled on Betaflight) handles the ROM bootloader's
broken SysTick and issues one extra clean reset before normal startup resumes.

## Project structure

```
Core/Src/main.c              Application: LVGL UI + sensor loop
Core/Src/dfu.c               Software DFU trigger (RTC backup register)
Core/Inc/dfu.h
App/ina228.c                 INA228 I2C driver
App/ina228.h
App/st7789.c                 ST7789 SPI display driver
App/st7789.h
USB_DEVICE/App/usbd_cdc_if.c CDC receive ("bl" detection) + TX guard
Middlewares/Third_Party/lvgl LVGL v9.5.0
flash.py                     One-command flash script (Python + dfu-util)
dfu_flash.cmd                Manual dfu-util flash command
```

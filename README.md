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
┌─────────────────────────────────────┐
│  48.86V   │  +1234W                 │
│  +25.5A   │                         │
└─────────────────────────────────────┘
```

Font: Montserrat 36, colored labels (V=amber, I=cyan, P=lime). Updated at 10 Hz.

## Building

Build:
```powershell
make -j8
```

Clean:
```powershell
make clean
```

## Flashing

### Automated (firmware running, USB CDC connected)

```powershell
python flash.py COM50     # sends "bl", waits for DFU device, flashes
```

### Manual (board in DFU mode via BOOT0 + Reset)

```powershell
.\dfu_flash.cmd
```

## Serial telemetry

Open any serial terminal on the CDC port at 115200 baud.

- Every **1 s**: `V=48.86 I=+25.5 P=+1247`
- On first connect: INA228 error printed if sensor is not responding

## Software DFU trigger

Sending `bl` over CDC causes the firmware to reset into the ROM DFU bootloader.
The board re-enumerates as a USB DFU device and `flash.py` flashes it
automatically.  If the process is interrupted, the next boot is always normal.

## Project structure

```
Core/Src/main.c              Application: LVGL UI + sensor loop
Core/Src/dfu.c               Software DFU trigger (RTC backup register)
Core/Inc/dfu.h               DFU API header
App/ina228.c                 INA228 I2C driver
App/ina228.h
App/st7789.c                 ST7789 SPI display driver
App/st7789.h
USB_DEVICE/App/usbd_cdc_if.c CDC receive ("bl" detection) + TX guard
Middlewares/Third_Party/lvgl LVGL v9.5.0
flash.py                     One-command flash script (Python + dfu-util)
dfu_flash.cmd                Manual dfu-util flash command
```

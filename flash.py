#!/usr/bin/env python3
"""
flash.py — One-command firmware update over USB CDC.

Sends the "bl" bootloader-entry command to the running firmware via the
USB CDC serial port, waits for the board to re-enumerate as a USB DFU
device, then flashes build/Power_meter.bin with dfu-util.

Usage:
    python flash.py [PORT]      e.g.  python flash.py COM50
    (port is auto-detected if omitted)

Requires: pyserial, dfu-util on PATH
"""

import sys
import time
import subprocess
import os
import threading

# ------------------------------------------------------------------ #
#  1. Find / validate COM port                                         #
# ------------------------------------------------------------------ #
try:
    import serial
    import serial.tools.list_ports
except ImportError:
    print("ERROR: pyserial not installed.  Run: pip install pyserial")
    sys.exit(1)

if len(sys.argv) > 1:
    port = sys.argv[1]
else:
    ports = list(serial.tools.list_ports.comports())
    if not ports:
        print("No serial port found.  Connect the board over USB or pass port as argument.")
        sys.exit(1)
    port = ports[0].device
    print(f"Auto-selected port: {port}")

# ------------------------------------------------------------------ #
#  2. Send DFU trigger                                                 #
# ------------------------------------------------------------------ #
print(f"[1/4] Opening {port} at 115200 baud (DTR/RTS disabled) ...", flush=True)

# serial.Serial() blocks indefinitely on Windows if the port is unresponsive.
# Open in a thread with a hard timeout.
_ser_result = [None]
_ser_error  = [None]

def _open_serial():
    try:
        s = serial.Serial(port, 115200, timeout=2, write_timeout=2,
                          dsrdtr=False, rtscts=False)
        _ser_result[0] = s
    except Exception as e:
        _ser_error[0] = e

t = threading.Thread(target=_open_serial, daemon=True)
t.start()
t.join(timeout=5)

if t.is_alive():
    print(f"ERROR: serial.Serial() timed out after 5s on {port}.")
    print("       Is the board running and the CDC port enumerated?")
    sys.exit(1)

if _ser_error[0] is not None:
    print(f"ERROR opening {port}: {_ser_error[0]}")
    sys.exit(1)

ser = _ser_result[0]
print(f"      Port opened OK.")

print(f"[2/4] Sending b'bl' trigger ...", end=" ", flush=True)
try:
    time.sleep(0.1)
    n = ser.write(b"bl")
    ser.flush()
    ser.close()
    print(f"sent {n} bytes.")
except Exception as e:
    print(f"\nERROR writing to {port}: {e}")
    sys.exit(1)

# ------------------------------------------------------------------ #
#  3. Wait for board to re-enumerate as DFU device                    #
# ------------------------------------------------------------------ #
WAIT_S = 15
print(f"[3/4] Waiting up to {WAIT_S}s for DFU device to appear ...", flush=True)

import subprocess as _sp

dfu_ready = False
for i in range(WAIT_S):
    time.sleep(1)
    r = _sp.run(["dfu-util", "-l"], capture_output=True, text=True)
    if "0483:df11" in r.stdout or "0483:df11" in r.stderr:
        print(f"      DFU device found after {i+1}s.")
        dfu_ready = True
        break
    print(f"      {i+1}s — not yet ...", flush=True)

if not dfu_ready:
    print(f"ERROR: DFU device did not appear within {WAIT_S}s.")
    print("       Check that the board actually reset (try manually: hold BOOT0 + Reset).")
    sys.exit(1)

# ------------------------------------------------------------------ #
#  4. Locate firmware binary                                           #
# ------------------------------------------------------------------ #
fw_candidates = [
    "build/Power_meter.bin",
    "build/firmware.bin",
]
fw = next((p for p in fw_candidates if os.path.exists(p)), None)
if fw is None:
    print("ERROR: Firmware not found.  Run 'make' first.\nSearched:", fw_candidates)
    sys.exit(1)
fw_size = os.path.getsize(fw)
print(f"      Firmware: {fw}  ({fw_size} bytes)")

# ------------------------------------------------------------------ #
#  5. Flash with dfu-util                                              #
# ------------------------------------------------------------------ #
cmd = ["dfu-util", "-a", "0", "-s", "0x08000000:leave", "-S", "200364500000", "-D", fw]
print(f"[4/4] Running: {' '.join(cmd)}", flush=True)
print("-" * 60)
try:
    result = subprocess.run(cmd, timeout=120)
except subprocess.TimeoutExpired:
    print("-" * 60)
    print("ERROR: dfu-util timed out after 120s — is the board in DFU mode?")
    sys.exit(1)
print("-" * 60)
if result.returncode != 0:
    print(f"ERROR: dfu-util exited with code {result.returncode}.")
    sys.exit(result.returncode)

print("\nFlash complete.  Board is restarting.")

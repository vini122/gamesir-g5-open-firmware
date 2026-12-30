# Tools — send DFU, build, and flash over SWD

**English** · [Português](FERRAMENTAS.md)

This is the spoon-fed, step-by-step guide for the three things you will do
with this project:

1. **Send an update over Bluetooth** (DFU) — the controller already runs
   the open firmware and you only want another version. No opening needed.
2. **Build** the code on your computer and produce the update package.
3. **Flash over SWD** — first install or recovery, controller open, a
   programmer wired to the board pads. This also teaches you to **build
   your own programmer** from a plain ESP32 or an M5StickC PLUS2.

Everything runs on **Windows, Linux and macOS** with Python 3.10+.
The tools live in [`tools/`](../tools/).

> **The warning that matters:** the first SWD flash erases the stock
> firmware forever. Read protection (APPROTECT) is on, so there is no
> backup of the original **over ordinary SWD**. If you want to try
> preserving the official firmware before erasing, look at the advanced
> APPROTECT-glitch dump in
> [MarcoAbramo/wahoo-kickr-core-nrf52-firmware](https://github.com/MarcoAbramo/wahoo-kickr-core-nrf52-firmware)
> (another nRF52832 device, not tested on the G5; see
> [HARDWARE-AND-SWD.md](HARDWARE-AND-SWD.md#backing-up-the-stock-firmware-before-erasing-optional-advanced)).
> Bluetooth updates after that are safe and reversible (no
> anti-rollback).

![SWD flashing: open G5 board wired to an M5StickC PLUS2, powered from a power bank](images/gravacao-swd-m5stick.webp)

## Set up Python (once)

Install Python from <https://www.python.org/downloads/> (on Windows tick
"Add python.exe to PATH"). Then, in the repository folder:

```sh
pip install -r tools/requirements.txt
python tools/g5_dfu.py --scan-only
```

With the controller on nearby, it should find `Gamesir-G5` (or the current
mode name: `Wireless Controller` / `Xbox Wireless Controller`) or
`Gamesir-G5-DFU`. Found nothing? Turn the controller on (Home), move it
closer, check the PC Bluetooth is on. On Linux your user needs access to
the Bluetooth adapter (`bluetooth` group).

## 1. Send an update over Bluetooth (DFU)

You need a **signed DFU package** (`.zip`). The ready-made release ships
one; if you built your own, step 2 below produces it.

```sh
python tools/g5_dfu.py release/v0.42/g5_app_dfu_042.zip
```

What the tool does by itself:

1. Looks for the controller in **normal mode** first (any of the three
   modes) and asks it to reboot into DFU via the buttonless service.
2. If it is already advertising `Gamesir-G5-DFU`, uses that directly.
3. Sends the package with confirmed writes, showing the **real percentage**
   of bytes sent.
4. If the connection drops mid-way, reconnects and **resumes where it
   stopped** (bootloader offset/CRC), up to 5 attempts.
5. At the end, checks the controller is advertising again.

Turn off other PlayStation/Xbox controllers nearby while sending: the
names `Wireless Controller` and `Xbox Wireless Controller` are generic and
the tool may find the wrong device.

Common problems:

| Symptom | What to do |
|---|---|
| Controller not found | Turn it on with Home; it powers off after 30 s without a connection, so send right after turning it on |
| Dropped mid-way, won't resume | Run the same command again: resume is by offset/CRC |
| Bootloader rejected the package | Signed with another key: the package must match the public key in the flashed bootloader |
| Found another controller | Turn off nearby PS/Xbox controllers and retry |

## 2. Build on your computer

You need three things installed (large, from Nordic/ARM, so they are not
in this repository):

| What | Version | Where |
|---|---|---|
| nRF5 SDK | 15.3.0 | Nordic Semiconductor website (free download) |
| GNU Arm Embedded Toolchain | 10.3-2021.10 | Arm website |
| micro-ecc | v1.0 | GitHub `kmackay/micro-ecc` (bootloader only) |
| nrfutil | recent | `pip install nrfutil` (DFU package and settings) |
| make | any | Windows: MSYS2/Chocolatey/GnuWin32; Linux/macOS ship it |

Check what the tool can see before building:

```sh
python tools/g5_build.py --check --sdk PATH_TO_SDK --toolchain PATH_TO_TOOLCHAIN
```

It tells you plainly what is missing. Then build:

```sh
# application only (the usual case for DFU updates)
python tools/g5_build.py app --sdk PATH_TO_SDK --toolchain PATH_TO_TOOLCHAIN

# application + bootloader
python tools/g5_build.py tudo --sdk PATH_TO_SDK --toolchain PATH_TO_TOOLCHAIN
```

The tool copies the code into the SDK tree (the Makefiles use relative
paths), points the SDK at your toolchain, builds with the log on screen,
and leaves `g5_app.hex/.bin` (and `g5_bootloader.hex/.bin`) in `saida/`.

### Produce the signed DFU package

The bootloader requires a signed package (ECDSA P-256) but accepts any
version. The private key is **yours**: generate it once and keep it out of
the repository.

```sh
nrfutil keys generate my_private_key.pem
nrfutil keys display --key pk --format code my_private_key.pem > dfu_public_key.c
```

If you flash the release bootloader, it expects the author's key; to sign
with yours, replace `bootloader/dfu_public_key.c` with the generated file,
rebuild the bootloader and flash that bootloader over SWD once. From then
on:

```sh
python tools/g5_build.py app --sdk ... --toolchain ... \
    --dfu-zip saida/g5_app_dfu.zip --key-file my_private_key.pem \
    --app-version 43
python tools/g5_dfu.py saida/g5_app_dfu.zip
```

Build details and the settings that must not regress (RC clock, MTU, GATT
table): [BUILD-AND-INSTALL.md](BUILD-AND-INSTALL.md).

## 3. Flash over SWD (first install / recovery)

The controller is **open** and an SWD programmer is wired to the four board
pads. Left to right, looking at the chip side: **CLK, DIO, GND, VDD** —
the first three pads are round and the fourth, VDD, is square.
Wire **only CLK, DIO and GND**; VDD is sense-only and was not connected in
this project — the controller is powered over the USB cable. Never 5 V on
the pads: logic is 3.3 V.

![GameSir G5 board lying horizontally with the SWD pads marked: CLK, DIO, GND, and square VDD (do not connect)](images/placa-swd-marcada.png)

```text
SWD pads (left -> right, chip side):
  o       o       o       []
 CLK     DIO     GND      VDD (square, do not connect)
  1       2       3        4
```

The first three pads are round; the fourth, **VDD**, is square.


Full-board and M5Stick photos, pin table and per-programmer wiring
diagrams: [HARDWARE-AND-SWD.md](HARDWARE-AND-SWD.md).

### Step 0 — check without flashing anything

Always start by reading. The chip IDCODE must answer `0x2BA01477`:

```sh
python tools/g5_swd.py check --probe openocd-cmsis-dap
python tools/g5_swd.py check --probe pyocd
python tools/g5_swd.py check --probe esp32-serial --port COM5
```

No answer? Stop: recheck wires, common GND and USB power. Never erase
blind.

### Which programmer to use

| You have | `--probe` | Install |
|---|---|---|
| J-Link | `openocd-jlink` or `jlink` | OpenOCD or J-Link Commander |
| CMSIS-DAP / DAPLink / Black Magic | `openocd-cmsis-dap` or `pyocd` | OpenOCD or `pip install pyocd` |
| Raspberry Pi Pico/Pico 2 with Debugprobe | `openocd-cmsis-dap` or `pyocd` | Debugprobe firmware on the Pico |
| ST-Link (original or clone) | `openocd-stlink` | OpenOCD |
| Nordic Command Line Tools | `nrfjprog` | nrfjprog |
| Plain ESP32 or M5StickC PLUS2 | `esp32-serial` | probe firmware (below) + `pip install pyserial` |

If reads are flaky, lower the clock: `--velocidade 100` (kHz).

### Flash the full release image (simplest path)

```sh
python tools/g5_swd.py flash --probe openocd-cmsis-dap \
    --imagem-completa release/v0.42/g5_completo_042.bin --apagar-original
```

The full image already carries SoftDevice + application + bootloader at
the right addresses. On first power-up it advertises `Gamesir-G5-DFU`:
install the release DFU package (step 1) and it then boots normally. Test
advertising, pairing and one full DFU update **before closing the
controller**.

### Flash by region (you built it yourself)

```sh
python tools/g5_swd.py flash --probe pyocd \
    --softdevice PATH/s132_nrf52_6.1.1_softdevice.hex \
    --bootloader saida/g5_bootloader.hex \
    --app saida/g5_app.hex \
    --apagar-original
```

Addresses: SoftDevice `0x00000`, application `0x26000`, bootloader
`0x78000`, settings `0x7F000` (optional: without valid settings it boots
into DFU, which also works). To update **one region only** without
erasing the rest, use `--sem-apagar` and pass just that region.

Without `--apagar-original` the tool refuses to erase — that is the guard
against wiping the stock firmware by accident. `--dry-run` only prints
the commands it would run.

## Build your own SWD programmer with an ESP32 or M5StickC PLUS2

No commercial programmer? A plain ESP32 dev board or an M5StickC PLUS2
becomes an SWD programmer with the firmware in
[`tools/esp32-swd-probe/`](../tools/esp32-swd-probe/). Same codebase for
both — the M5StickC PLUS2 **is** an ESP32 with a screen and battery; what
changes is the build (board and pins), not the protocol.

![GameSir G5 board wired to an M5StickC PLUS2 with labels: CLK, DIO, GND, and square VDD (do not connect); G36/G25 to CLK, G26 to DIO, and GND to GND](images/m5stick-swd-marcado.webp)

### Wiring

```text
M5StickC PLUS2              GameSir G5
G25 (label G36/G25) ------> CLK
G26 ----------------------> DIO
GND ----------------------> GND
                            VDD: do not connect

Generic ESP32               GameSir G5
GPIO18 -------------------> CLK
GPIO19 -------------------> DIO
GND ----------------------> GND
                            VDD: do not connect
```

The M5Stick `G36/G25` label is one physical pin: G36 is input-only on the
ESP32, the clock is generated by **G25**. Power the controller over its
USB cable (or a power bank, as in the top photo) and the ESP32/M5Stick
over its own USB. GND must always be common.

### Flash the probe firmware

With [PlatformIO](https://platformio.org/) installed:

```sh
cd tools/esp32-swd-probe
pio run -e esp32dev -t upload        # generic ESP32
pio run -e m5stickc-plus2 -t upload  # M5StickC PLUS2
```

Or open `src/main.cpp` in the Arduino IDE, pick the ESP32/M5StickC PLUS2
board and upload. For other pins, build with
`-DG5_SWCLK_PIN=XX -DG5_SWDIO_PIN=YY` (avoid strapping/boot, flash and
PSRAM pins on your board).

### Use the probe

Find the serial port (Windows: Device Manager, e.g. `COM5`; Linux:
`/dev/ttyUSB0`; macOS: `/dev/cu.usbserial-*`) and:

```sh
python tools/g5_swd.py check --probe esp32-serial --port COM5
python tools/g5_swd.py flash --probe esp32-serial --port COM5 \
    --imagem-completa release/v0.42/g5_completo_042.bin --apagar-original
```

The probe speaks a simple text protocol at 115200 (`PING`, `IDCODE`,
`READ`, `WRITE`, `ERASEALL CONFIRM`, `RESET`) — you can test it in a
serial monitor: send `IDCODE` and it answers `OK 2BA01477` if the wiring
is right. It refuses to erase if the IDCODE is not the expected one.

> The ESP32/M5Stick probe is the DIY option: bit-banged, slow and
> conservative on purpose. Flashing often? A commercial J-Link or
> CMSIS-DAP is faster and sturdier. Either way the procedure is the same:
> IDCODE first, firm wires, don't move anything while writing, verify by
> reading back.

## Quick recovery

| Situation | Path |
|---|---|
| Advertises `Gamesir-G5-DFU` | Send the DFU package (step 1), no opening |
| Advertises the mode name but the app is broken | Send DFU via buttonless (step 1) |
| Advertises nothing | SWD: `check`, then flash the full image |
| Flashed but Bluetooth never comes up | SoftDevice missing: reflash the full image (it is inside) |
| Wrong device found by DFU | Turn off nearby PS/Xbox controllers |

## Command summary

```sh
pip install -r tools/requirements.txt
python tools/g5_dfu.py --scan-only
python tools/g5_dfu.py release/v0.42/g5_app_dfu_042.zip
python tools/g5_build.py --check --sdk ... --toolchain ...
python tools/g5_build.py app --sdk ... --toolchain ... --dfu-zip saida/g5_app_dfu.zip --key-file my_private_key.pem
python tools/g5_swd.py check --probe openocd-cmsis-dap
python tools/g5_swd.py flash --probe openocd-cmsis-dap --imagem-completa release/v0.42/g5_completo_042.bin --apagar-original
```

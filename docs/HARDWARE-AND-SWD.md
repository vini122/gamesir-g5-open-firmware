# Hardware and SWD — GameSir G5

[Português](HARDWARE-E-SWD.md) · **English**

## Board

- Main MCU: **Nordic nRF52832 QFAA** (512 KB flash, 64 KB RAM), **S132
  6.1.1** SoftDevice.
- There is **no 32 kHz crystal** on the board. The low-frequency clock is
  the calibrated **internal RC** (`NRF_SDH_CLOCK_LF_SRC=0`, `RC_CTIV=16`,
  `RC_TEMP_CTIV=2`, `LF_ACCURACY=1`) in both application and bootloader.
  Configuring XTAL makes the controller fail to advertise.
- A second chip (USB/IAP, 8051) handles USB and some buttons/LEDs, talking
  to the nRF52832 over UART.
- No vibration motor.

![Whole GameSir G5 board opened: main chip, USB chip, and SWD pads highlighted](images/placa-inteira.webp)

## Flash map

| Region | Address | Notes |
|---|---|---|
| MBR + S132 SoftDevice | `0x00000`–`0x25FFF` | do not erase when updating only the app |
| Application | `0x26000` | linker: FLASH `0x26000`, RAM `0x20003000` |
| Persisted mode (default/PS4/Xbox) | `0x6F000` | dedicated page; DFU does not erase it |
| Diagnostic log | `0x70000`–`0x74FFF` | persistent, readable over BLE |
| DFU bootloader | `0x78000`–`0x7DFFF` | six 4 KiB pages |
| MBR parameters | `0x7E000` | |
| Bootloader settings | `0x7F000` | app CRC/validation |

Expected UICR:

- `0x10001014` (bootloader) = `0x78000`
- `0x10001018` (MBR parameters) = `0x7E000`
- `0x1000120C` (NFCPINS) = `0xFFFFFFFE`, freeing P0.09/P0.10 as GPIO.
  Without it, D-pad down/left die. The application also fixes this at
  startup.

## Pins

Buttons are active-low with pull-ups unless stated otherwise.

| Function | Pin | Notes |
|---|---|---|
| L1 / R1 | P0.06 / P0.07 | |
| L2 / R2 | P0.04 / P0.05 | digital triggers |
| D-pad up/right/down/left | P0.08 / P0.11 / P0.09 / P0.10 | P0.09/P0.10 require NFCPINS disabled |
| Buttons 1/2/3/4 | P0.12 / P0.13 / P0.14 / P0.15 | stock firmware also has TWI0 on P0.14/P0.15 |
| Stick click (L5) | P0.26 | |
| Home | P0.28 | hold 3 s to power off; Home+1/2/3 for 5 s switches mode |
| Paddles | P0.24 / P0.23 / P0.22 / P0.21 | P0.21 is B+; see known defect |
| R5 | P0.27 | |
| Stick X / Y | AIN1/P0.03 / AIN0/P0.02 | SAADC, one channel at a time |
| Trackpad | SCL P0.20, SDA P0.19, IRQ P0.18 | bit-banged I2C, write address `0x20` |
| USB-chip UART | RX P0.16 (pull-up), TX P0.17 | 115200 baud, no flow control |
| USB-chip control | P0.00 high, P0.01 low at boot | keep this during normal use |
| Power latch | P0.30 | output high from the start; pulling it low powers off |
| Charge | P0.29 | polarity still to confirm on hardware |
| Battery | AIN7/P0.31 (likely) | real sensing not implemented yet |

### Buttons coming from the USB chip (UART)

Select, Start, Mode, battery, turbo, mouse, and L4/R4 are **not**
nRF52832 GPIOs. The USB chip sends `A7 7A 02 [lo] [hi] [CRC8]` frames with
a 16-bit virtual state (reflected CRC8 polynomial `0x8C`, payload only). In
the other direction, the nRF sends `A6 6A 02 [LED] [state] [CRC8]` about
every 100 ms: bits 0–3 are the four top LEDs and bits 4–6 are the Home LED
color channels (green `0x10`, blue `0x20`, red `0x40`; combinations make
purple, cyan, yellow, and white).

Do not drive P0.16/P0.17 as ordinary GPIO. Doing exactly that in early LED
scanning injected garbage into the USB chip and killed those buttons.

## Opening the controller and wiring SWD

1. Power the controller off and unplug USB. Open the shell carefully around
   the flex cables (trackpad) and battery. Do not puncture or bend the
   battery.
2. Find the **four SWD pads**. Looking at the chip side, left to right:
   **CLK, DIO, GND, VDD**. The first three pads are **round** and the
   fourth (**VDD**) is **square**.

![GameSir G5 board lying horizontally with the SWD pads marked: CLK, DIO, GND, and square VDD (do not connect)](images/placa-swd-marcada.png)

```text
SWD pads (left -> right, chip side):
  o       o       o       []
 CLK     DIO     GND      VDD (square, do not connect)
  1       2       3        4
```

The first three pads are round; the fourth, **VDD**, is square.


3. Connect only `CLK`, `DIO`, and `GND` to the programmer. The `VDD` pad is
   only a voltage reference/sense input for programmers that have one. In
   the procedure used by this project it was **not connected**, and the
   controller was powered over USB. Never feed 5 V into the pad and never
   put 5 V on CLK/DIO: the nRF52832 uses 3.3 V logic.
4. Use short, firm wires and a common ground. Poor contact during flashing
   already caused mid-write failures in this project; check continuity
   before erasing anything.
5. With the controller powered over USB, first do a **read only** check:
   the nRF52832 IDCODE should answer `0x2BA01477`. If it does not, stop and
   recheck wiring/power. Do not try erasing blind.

### General wiring diagram

```text
SWD programmer                       GameSir G5 pads (left -> right)
--------------                       ------------------------------
SWCLK  ----------------------------> CLK
SWDIO  ----------------------------> DIO
GND    ----------------------------> GND
VTref/VDD sense (optional) - - - - > VDD   (sense only; do not power)
5 V    ---- DO NOT CONNECT --------X  any pad
```

Power the controller over USB while reading/flashing unless your programmer
and procedure have been validated to power the board at 3.3 V with enough
current. Do not connect two power sources at once without knowing how they
interact.

## SWD programmer options

Every option below must speak **SWD** (not JTAG only), use 3.3 V logic, and
be able to run `ERASEALL`/erase and flash the nRF52832. Before erasing,
confirm the IDCODE and, if the tool allows it, read registers/regions
without writing.

### Used in this project: M5StickC PLUS2 (ESP32)

![GameSir G5 board wired to an M5StickC PLUS2 with labels: CLK, DIO, GND, and square VDD (do not connect); G36/G25 to CLK, G26 to DIO, and GND to GND](images/m5stick-swd-marcado.webp)

![SWD flashing: open G5 board wired to an M5StickC PLUS2, powered from a power bank](images/gravacao-swd-m5stick.webp)

Building the programmer and using the tool, step by step: [TOOLS.md](TOOLS.md).

The author used an **M5StickC PLUS2** turned into an SWD programmer by
custom firmware, controlled from a local network page. The wiring that
worked was:

```text
M5StickC PLUS2                       GameSir G5
--------------                       ----------
G26  ------------------------------> DIO
G36/G25 (CLK in the firmware used) -> CLK
GND  ------------------------------> GND
VDD pad ----------------------------  do not connect
```

The controller stayed powered over USB. The probe confirmed IDCODE
`0x2BA01477` before erasing. If you reproduce this path, the ESP32 firmware
needs GPIO bit-banged SWD with conservative timing, IDCODE reading, erase,
flash writing with read-back verification, and recovery/resume behavior if
a wire drops. Do not use ESP32 strapping/boot pins without checking the
specific board, and do not expose the control page outside the local
network.

### Generic ESP32

A regular ESP32 board can also become an SWD programmer with custom
firmware (bit-banging on two GPIOs) or a probe project compatible with that
board. Pick two free 3.3 V GPIOs, one for `SWCLK` and one for `SWDIO`,
connect common ground, and leave the G5 VDD pad unconnected or sense-only.

```text
ESP32 (placeholder names; check your board)
GPIO_SWCLK -------------------------> CLK
GPIO_SWDIO -------------------------> DIO
GND --------------------------------> GND
3V3/5V -----------------------------  do not connect to the VDD pad
```

Avoid GPIOs tied to flash, PSRAM, USB, boot/strapping, or board peripherals.
Start with a low SWD clock, such as tens/hundreds of kHz, and raise it only
after stable reads. An ESP32 is not a ready-made SWD programmer from the
factory: without probe firmware, it cannot flash the nRF52.

### J-Link

The most direct commercial option for nRF52. Connect `SWCLK`, `SWDIO`, and
`GND`; `VTref` may go to the VDD pad only as a voltage reference if the
model requires it. Do not use a J-Link power output on the pad without
confirming voltage/current and unplugging the controller USB.

```text
J-Link SWCLK -> CLK
J-Link SWDIO -> DIO
J-Link GND   -> GND
J-Link VTref -> VDD (optional, sense only)
```

Typical tools: J-Link Commander, nrfjprog/Nordic Command Line Tools, or
OpenOCD, depending on model and license.

### CMSIS-DAP / DAPLink

CMSIS-DAP probes, including DAPLink boards and Black Magic Probe in a
compatible mode, work with OpenOCD/pyOCD when they support nRF52832 and
`ERASEALL`. Wire by the names printed on the probe:

```text
CMSIS-DAP SWCLK -> CLK
CMSIS-DAP SWDIO -> DIO
CMSIS-DAP GND   -> GND
CMSIS-DAP VTref -> VDD (optional, sense only)
```

Make sure the probe is not in JTAG-only mode and that its logic level is
3.3 V. Some old DAPLink firmwares have speed/buffer limits; lower the SWD
clock if IDCODE reads are unstable.

### ST-Link

An ST-Link, original or clone, can speak SWD to the nRF52832 through
OpenOCD, but it was made for STM32 parts. Confirm support in your version
or clone, 3.3 V logic, and power-pin behavior. Do not connect the ST-Link
`3.3V` pin to the G5 while the controller is USB-powered.

```text
ST-Link SWCLK -> CLK
ST-Link SWDIO -> DIO
ST-Link GND   -> GND
ST-Link 3.3V  -> do not connect (or sense only if the clone has VTref)
```

If OpenOCD identifies the target but erase/flash fails, lower the clock and
try another programmer before insisting: clones vary a lot.

### Raspberry Pi Pico / Pico 2 with Debugprobe

A Raspberry Pi Pico or Pico 2 running **Debugprobe** firmware becomes a
CMSIS-DAP probe. With the standard Debugprobe pinout:

```text
Pico GP2 (SWCLK) -> CLK
Pico GP3 (SWDIO) -> DIO
Pico GND         -> GND
Pico VSYS/3V3    -> do not connect to the VDD pad
```

The Debugprobe UART pins (GP4/GP5) are optional and are not the G5 SWD
interface. Use OpenOCD/pyOCD with the CMSIS-DAP interface. Update the
Debugprobe firmware first and confirm the pinout of the installed version,
because derivative projects may move the GPIOs.

## Checklist before erasing

- [ ] Pads checked against the photo: CLK, DIO, GND (round) and VDD (square), left to right.
- [ ] Only CLK/DIO/GND connected; VDD not powered.
- [ ] Controller stably powered over USB.
- [ ] IDCODE read as `0x2BA01477` more than once.
- [ ] Stock backup decided: either an advanced dump made and verified
      (section below), or you accept that erasing is one-way.
- [ ] SoftDevice, bootloader, application, and settings verified.
- [ ] DFU key decided: release bootloader, or a bootloader rebuilt with
      your own public key.
- [ ] Enough time and firm wires to finish without moving the controller.

### Backing up the stock firmware before erasing (optional, advanced)

Ordinary SWD cannot back it up: the stock firmware has **APPROTECT
enabled**, which blocks reading flash/UICR.

If you want to try preserving the official/factory firmware **before**
the first `ERASEALL`, look at
[MarcoAbramo/wahoo-kickr-core-nrf52-firmware](https://github.com/MarcoAbramo/wahoo-kickr-core-nrf52-firmware).
For another nRF52832 device (Wahoo KICKR CORE), it documents an ESP32
programmer with an **APPROTECT voltage glitch** to dump flash and UICR,
and to flash back afterwards. That is the reference given here for
anyone who really wants to attempt a backup before erasing.

Important limits:

- **It has not been tested on the GameSir G5 in this project.** The G5
  board, pads, power arrangement, and glitch point (DEC1) must be checked
  on real hardware; do not copy the KICKR CORE wiring blindly.
- It is not the same as the ordinary SWD probe in
  [`tools/esp32-swd-probe/`](../tools/esp32-swd-probe/): that reads the
  IDCODE, erases, and flashes, but does **not** glitch or read protected
  firmware.
- Glitching can fail repeatedly and can damage/brick the device. Success
  on the other device does not guarantee success on the G5.
- If you try it: dump **before** any `ERASEALL`, save the full flash
  (512 KiB) and UICR (4 KiB), repeat the read, and compare size/hash of
  the copies. Keep the dump private: it is proprietary firmware and may
  contain device data; do not publish or redistribute it.
- Only assume there is a way back if the dump is complete and verified.
  If the dump fails, the decision is unchanged: erasing is one-way.

### The point of no return

Without a valid dump from the advanced method above, the first
`ERASEALL` erases stock forever and unlocks chip readout. Only do it
with SoftDevice, bootloader, application, and settings already built and
verified, and with time to finish flashing without interruption. The
flashing walkthrough is in
[BUILD-AND-INSTALL.md](BUILD-AND-INSTALL.md).

### Recovery

- If the application advertises `Gamesir-G5-DFU`, or the mode name, it can
  be recovered/updated over Bluetooth without opening it.
- If nothing advertises (corrupted bootloader/SoftDevice, or an app that
  hangs before advertising), recovery is over SWD by rewriting the regions
  in the flash map. Keep the programmer around and do not close the
  controller before testing advertising, pairing, and one full DFU update.

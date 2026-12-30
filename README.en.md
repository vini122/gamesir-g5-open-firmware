# Open firmware for the GameSir G5

[Português](README.md) · **English**

Alternative firmware, written from scratch from hardware analysis and the
behavior of the stock firmware, for the **GameSir G5** controller
(Nordic **nRF52832**, Bluetooth Low Energy).

Current source version in this repository: **0.47**.

> **Description / Descrição:** Open firmware for the GameSir G5 —
> GameSir/PS4/Xbox modes, real battery level, four-button trackpad,
> color LED, and free Bluetooth updates. · Firmware aberto para o
> GameSir G5 — modos GameSir/PS4/Xbox, bateria real, trackpad em quatro
> botões, LED colorido e atualização livre por Bluetooth.

> **Important warning:** installing this firmware requires opening the
> controller and flashing over SWD the first time. The stock firmware has
> read protection (APPROTECT) enabled, so **the original firmware cannot
> be backed up over ordinary SWD**. If you want to try preserving the
> factory firmware before erasing, look at the advanced APPROTECT-glitch
> dump method in
> [MarcoAbramo/wahoo-kickr-core-nrf52-firmware](https://github.com/MarcoAbramo/wahoo-kickr-core-nrf52-firmware)
> (ESP32 plus glitch circuitry, made for another nRF52832 device;
> **not tested on the G5** and with risks of its own). Without a valid,
> verified dump, once erased there is no way back to the factory
> firmware. Proceed at your own risk: an interrupted flash can leave the
> controller unable to boot, recoverable only over SWD. This is not an
> official GameSir product. See
> [backing up before erasing](docs/HARDWARE-AND-SWD.md#backing-up-the-stock-firmware-before-erasing-optional-advanced).

The repository contains the **source code, documentation, and a ready-made
release** (`release/v0.42/`): full flash image, S132 SoftDevice, open
bootloader, 0.42 application, and signed DFU package, with hashes and
release notes. The ready-made release is still **v0.42**; the source in
`app/` is already **0.47** (what's new below), with no ready-made release
of its own yet. It also ships **ready-made tools** in `tools/` to send DFU
over Bluetooth, build, and flash over SWD (including building your own
programmer from an ESP32/M5StickC PLUS2), taught step by step in
[docs/TOOLS.md](docs/TOOLS.md). The Nordic/ARM SDK and toolchain are not
included, by design.

## What already works

Tested on real hardware (Windows, Bluetooth):

- **Analog stick** with filtering and dead zone, and an 8-way **D-pad**
  including diagonals.
- **Physical buttons**: L1/L2/R1/R2, buttons 1–4, stick click, Home, and
  rear paddles (L4/R4/L5/R5).
- **Select, Start, Mode, battery, turbo, and mouse**: these do not reach
  the nRF52832 through GPIO. They come from the secondary USB chip over
  UART (115200 baud, RX=P0.16, TX=P0.17, `A7 7A` frames). The parser is
  implemented and all of them respond, including **long presses**.
- **Trackpad** split into four regions: X (left), Y (top), B (right), and
  A (bottom), with no dead zone between them. One button per region,
  decided on the first sample and latched until release.
- **SDL mapping** matching the stock firmware on Windows
  (`a:b16, b:b19, back:b10, start:b11, guide:b12, paddles b24–b27`, etc.).
- **Home LED** driven by the `A6 6A` frame to the USB chip: a smooth color
  gradient at power-on (finishing in the mode color even if it connects
  meanwhile), solid when connected, and blinking when disconnected, like
  stock.
- **Holding Home for 3 seconds powers off** the controller, using the
  stock shutdown sequence, entering SYSTEMOFF and waking on Home with no
  reset needed.
- **Automatic power-off after 30 seconds without a connection** and after
  **3 minutes without activity** (buttons/D-pad/trackpad/stick reset the
  counter).
- **Long-press to power on**: hold Home for 2 seconds; a short tap does
  not turn it on. **Plugging in the charger while off only charges** — it
  does not power on or advertise Bluetooth (first top LED blinking); a
  long press powers on while plugged in.
- **Real battery level**: VBAT sensing (AIN7/P0.31) once per second with
  filtering, a hardware-calibrated percentage, and an updated BAS service
  (no longer fixed at 100); top LEDs show the level at power-on and on
  plug/unplug, and DFU updates on critical battery without charging are
  deferred.
- **Three identity modes**, switched by holding Home + a number button for
  5 seconds, either at power-on or while already on. The controller
  restarts in the selected mode and stores it in flash:

  | Combo | Mode | BLE name | VID:PID | Home color |
  |---|---|---|---|---|
  | Home+1 | Default | `Gamesir-G5` | 05AC:057A | cyan |
  | Home+2 | PlayStation | `Wireless Controller` | 054C:09CC | blue |
  | Home+3 | Xbox | `Xbox Wireless Controller` | 045E:0B13 | green |
  | Home+4 | reserved | — | — | — |

  Each mode has its **own BLE address (MAC), IRK, and separately stored
  bond**: all three modes can be paired with the same PC, one at a time,
  and later switched without removing the device or pairing again.
- **Bluetooth updates (buttonless DFU)** after the first SWD install, with
  a bootloader that has **no anti-rollback lock**: any application version
  is accepted, including downgrades.
- **Persistent diagnostic log** in flash, readable over BLE (Nordic UART
  Service style), available in every mode together with DFU.

## What was restored from stock

- Default `Gamesir-G5` identity, 05AC:057A, and the stock HID report. The
  stock Report Reference ID 0 defect that made Windows discard the
  controller was **not** reproduced; this firmware uses a valid ID.
- Virtual buttons from the USB chip over UART (select/start/mode/battery/
  turbo/mouse/L4/R4) and the periodic `A6 6A` LED/state frame.
- Top LEDs following button presses; Home LED by mode, blinking while
  disconnected and solid while connected.
- P0.30 power latch, Home shutdown sequence, and P0.00/P0.01 USB-chip
  control pins at boot.
- Button/axis mapping matching the stock SDL mapping.

## What changed compared with stock

- Trackpad as four X/Y/B/A buttons with no dead zone. Stock had
  configurable zones and a mouse mode.
- PlayStation/Xbox modes through Home+2/Home+3. Stock did not have them.
- Fluid power-on color gradient (4 s) and per-mode colors
  (cyan/blue/green).
- Real battery level on BAS, power-off after 30 s without a connection
  and 3 min without activity, long-press power-on, and charge-while-off
  without powering on.
- Bootloader without anti-rollback: install any version, forward or back.
- BLE diagnostic log.

## What does not work yet / known limitations

- **B+ (the P0.21 paddle) still crashes/reboots the controller** when
  pressed. It is the project's oldest defect and still has no proven
  cause. In 0.39 the MCU pin was disconnected and the button began to be
  read from the trackpad's saturated signature, without BLE/I2C/flash
  storms, and the controller still drops — pointing to an electrical or
  mechanical cause (flex cable, battery, a short while pressing), not yet
  solved in firmware.
- **Battery calibration is anchored on one measured point** (charging,
  raw 552 = 65%; verified in use, BAS at 75%): the full curve still needs
  full/near-empty samples to be closed out for good.
- **Wired USB mode is not reproduced**: the stock USB-chip functions
  (wired Xbox 360 controller, ADB/virtual touch on Android) are not in this
  firmware. The secondary chip is used only for virtual buttons and LEDs.
- **Trackpad-as-mouse** (cursor) is not implemented; it is buttons/axes only.
- **PlayStation mode is identity plus report format over BLE**, not a real
  DualShock 4: no gyro, lightbar, or vibration, and triggers are digital
  (0 or full). The G5 has no vibration motor, so Xbox-mode rumble is
  accepted and ignored.
- The trackpad occasionally shows ghost touches/oscillation after some use,
  including on versions considered stable; a hardware component (flex
  cable) has not been ruled out.
- Audible whine reported in use, cause not isolated.
- Home+4 is reserved and has no function yet.
- No application watchdog and no physical DFU-entry button: a valid app
  that hangs before advertising can only be recovered over SWD. Do not
  flash experimental builds without SWD at hand.

## Repository layout

```text
app/          application (main.c, g5_core, g5_hw, config, Makefile, linker)
bootloader/   open DFU bootloader (no anti-rollback) + public key
tests/        host test for zone/button logic (test_core.c)
docs/         hardware, pins, SWD, and build/install walkthrough
docs/TOOLS.md spoon-fed guide: DFU, build, SWD, DIY ESP32 programmer
tools/        DFU sender, builder, SWD flasher, ESP32/M5Stick probe
release/      ready-made v0.42 release files and notes
```

## What you need

- A GameSir G5 you can open; the first install is over SWD.
- An nRF52-compatible SWD programmer and thin wires for the board pads.
  Options explained in [docs/HARDWARE-AND-SWD.md](docs/HARDWARE-AND-SWD.md):
  M5StickC PLUS2/ESP32 with SWD firmware, J-Link, CMSIS-DAP/DAPLink,
  ST-Link, or Raspberry Pi Pico with Debugprobe.
- **nRF5 SDK 15.3.0** from Nordic, including **S132 6.1.1** SoftDevice.
- **GNU Arm Embedded Toolchain 10.3-2021.10** (`arm-none-eabi-gcc` 10.3.1).
- **micro-ecc v1.0**, built inside the SDK; the bootloader uses it.
- **nrfutil** to generate DFU packages and the settings file.
- A Nordic BLE DFU client, such as nRF Connect, for later updates.

None of that is included in this repository, by design.

## Build (summary)

The spoon-fed walkthrough with the ready-made tools is in
[docs/TOOLS.md](docs/TOOLS.md); the reference is
[docs/BUILD-AND-INSTALL.md](docs/BUILD-AND-INSTALL.md). In
short, the Makefiles expect the code inside the SDK tree:

```sh
# application
cp -R app  <SDK>/examples/ble_peripheral/ble_app_g5
make -C <SDK>/examples/ble_peripheral/ble_app_g5/pca10040/s132/armgcc

# bootloader
cp -R bootloader <SDK>/examples/dfu/bootloader_g5_livre
make -C <SDK>/examples/dfu/bootloader_g5_livre/pca10040_ble/armgcc
```

First point the SDK at the toolchain (`GNU_INSTALL_ROOT` in
`components/toolchain/gcc/Makefile.posix` or `Makefile.windows`) and build
micro-ecc under `external/micro-ecc`.

## Install (summary)

1. **First time, over SWD** with the controller open: flash the S132
   SoftDevice, bootloader, application, settings, and UICR. Addresses and
   order are in [docs/BUILD-AND-INSTALL.md](docs/BUILD-AND-INSTALL.md);
   pads, wiring diagrams, and programmer options are in
   [docs/HARDWARE-AND-SWD.md](docs/HARDWARE-AND-SWD.md). Erasing the chip
   erases the stock firmware forever. If you want to attempt a backup,
   do it **before** `ERASEALL` using the optional/advanced method in the
   warning above and verify the dump; ordinary SWD cannot read it because
   of APPROTECT.
2. **Afterwards, over Bluetooth**: generate a signed DFU package with
   `nrfutil` and send it to `Gamesir-G5-DFU`, or through the buttonless
   service while connected in any mode. There is no anti-rollback: any
   version is accepted.

### About the signing key

The bootloader requires a **signed** DFU package (ECDSA P-256), but accepts
any version. Only the **public key** is in this repository
(`bootloader/dfu_public_key.c`); the matching private key is **not**
published here. In practice:

- To sign your own packages, generate your own key pair with `nrfutil`,
  replace `dfu_public_key.c` with your public key, rebuild the bootloader,
  and flash that bootloader during the first SWD install. From then on you
  sign with your private key, which stays only with you.
- Without replacing the public key, you can build the application but
  cannot generate a DFU package accepted by a bootloader flashed with this
  repository's key.

## Hardware at a glance

- MCU: nRF52832 (512 KB flash / 64 KB RAM), no 32 kHz crystal. The LF
  clock is the calibrated internal RC; do not switch it to XTAL.
- Flash map: SoftDevice `0x00000`, application `0x26000`, persisted mode
  `0x6F000`, log `0x70000`, bootloader `0x78000`, MBR parameters `0x7E000`,
  settings `0x7F000`.
- Trackpad bit-banged I2C: SCL P0.20, SDA P0.19, IRQ P0.18.
- Secondary USB chip over 115200 baud UART: RX P0.16, TX P0.17.
- Power latch P0.30; charge P0.29 (high = charging, confirmed in the
  log); battery AIN7/P0.31 (confirmed in the log).

![Whole GameSir G5 board opened: main chip, USB chip, and SWD pads highlighted](docs/images/placa-inteira.webp)

![GameSir G5 board lying horizontally with the SWD pads marked: CLK, DIO, GND, and square VDD (do not connect)](docs/images/placa-swd-marcada.png)

```text
SWD pads (left -> right, chip side):
  o       o       o       []
 CLK     DIO     GND      VDD (square, do not connect)
  1       2       3        4
```

The first three pads are round; the fourth, **VDD**, is square.


![GameSir G5 board wired to an M5StickC PLUS2 with labels: CLK, DIO, GND, and square VDD (do not connect); G36/G25 to CLK, G26 to DIO, and GND to GND](docs/images/m5stick-swd-marcado.webp)

![SWD flashing: open G5 board wired to an M5StickC PLUS2, powered from a power bank](docs/images/gravacao-swd-m5stick.webp)

Details, pin table, wiring diagrams, and the SWD procedure:
[docs/HARDWARE-AND-SWD.md](docs/HARDWARE-AND-SWD.md).

## History

The path to 0.47, version by version, is in
[docs/HISTORICO.md](docs/HISTORICO.md) (Portuguese).

## Contributing

Issues and pull requests are welcome, especially: the B+ cause, full
battery calibration, trackpad mouse mode, a function for Home+4, and
PS4/Xbox mode testing
on other systems. When reporting a defect, include the version (Bluetooth
*firmware revision*), the mode, and what the log shows.

## License and trademarks

Application and bootloader code from this project: choose a license when
publishing; none has been selected yet. The bootloader is based on Nordic's
nRF5 SDK `secure_bootloader` example, which remains under Nordic's license.
GameSir, PlayStation, DualShock, and Xbox are trademarks of their owners;
this is an independent project with no affiliation.

# Build and install

**English** · [Português](COMPILAR-E-INSTALAR.md)

The spoon-fed guide, with the ready-made tools, is [TOOLS.md](TOOLS.md).
This page is the reference summary.

## Tool and version table

| Tool | Version |
|---|---|
| nRF5 SDK | 15.3.0 (`nRF5_SDK_15.3.0_59ac345`) |
| SoftDevice | S132 6.1.1 (FWID `0xB7`), ships in the SDK |
| GNU Arm Embedded Toolchain | 10.3-2021.10 (`arm-none-eabi-gcc` 10.3.1) |
| micro-ecc | v1.0, built inside the SDK (bootloader only) |
| nrfutil | DFU packages and settings |
| SWD programmer | nRF52-capable (first install) |
| BLE DFU client | `tools/g5_dfu.py`, nRF Connect, or equivalent |

## Build

```sh
python tools/g5_build.py --check --sdk PATH_TO_SDK --toolchain PATH_TO_TOOLCHAIN
python tools/g5_build.py tudo --sdk PATH_TO_SDK --toolchain PATH_TO_TOOLCHAIN
```

Manually, the Makefiles expect the code inside the SDK tree:

```sh
cp -R app <SDK>/examples/ble_peripheral/ble_app_g5
make -C <SDK>/examples/ble_peripheral/ble_app_g5/pca10040/s132/armgcc

cp -R bootloader <SDK>/examples/dfu/bootloader_g5_livre
make -C <SDK>/examples/dfu/bootloader_g5_livre/pca10040_ble/armgcc
```

Point the SDK at the toolchain first (`GNU_INSTALL_ROOT` in
`components/toolchain/gcc/Makefile.posix` or `Makefile.windows`, path
ending in `/bin/`) and build micro-ecc in `external/micro-ecc`.

`sdk_config.h` settings that must not regress: LF clock on the internal
RC (no 32 kHz crystal on the board), MTU 247,
`NRF_SDH_BLE_VS_UUID_COUNT=2`, GATT attribute table 3072 (PS4/Xbox modes),
UART log off (its TX would be P0.06, which is L1).

The bootloader is the SDK `secure_bootloader` BLE example with:
`NRF_DFU_APP_DOWNGRADE_PREVENTION 0` and version validation always
accepted (**no anti-rollback**), buttonless/GPREGRET DFU entry with no
physical button, `Gamesir-G5-DFU` advertising, internal RC LF clock, P0.30
power latch high first thing in `main()`, and ECDSA signature still
required with the public key in `bootloader/dfu_public_key.c`.

## Signing key (read before flashing)

Only the **public** key is in this repository; the private key is not
published. To sign your own DFU packages:

```sh
nrfutil keys generate my_private_key.pem
nrfutil keys display --key pk --format code my_private_key.pem > dfu_public_key.c
```

Replace `bootloader/dfu_public_key.c`, rebuild the bootloader and flash
**that** bootloader on the first SWD install. Keep the private key out of
the repository. Flashing a bootloader whose private key you do not have
means no DFU package you sign will be accepted (SWD recovery still works).

## First install (SWD, controller open)

Wiring, programmer options (M5StickC PLUS2/ESP32 DIY probe, J-Link,
CMSIS-DAP, ST-Link, Pico Debugprobe) and the pre-erase checklist:
[HARDWARE-AND-SWD.md](HARDWARE-AND-SWD.md) and [TOOLS.md](TOOLS.md).

Optional step 0, before erasing: if you want to attempt a backup of the
official/factory firmware, do it now with the advanced APPROTECT-glitch
dump method from
[MarcoAbramo/wahoo-kickr-core-nrf52-firmware](https://github.com/MarcoAbramo/wahoo-kickr-core-nrf52-firmware)
and verify the full flash + UICR (see
[HARDWARE-AND-SWD.md](HARDWARE-AND-SWD.md#backing-up-the-stock-firmware-before-erasing-optional-advanced)).
Ordinary SWD cannot read it because of APPROTECT, and that method has not
been tested on the G5.

Order: `ERASEALL` (without a valid dump from step 0, this erases the
stock firmware forever), SoftDevice at `0x00000`, bootloader at `0x78000`,
application at `0x26000`, settings at `0x7F000` (optional: without valid
settings it boots into `Gamesir-G5-DFU`, also a valid path). Check UICR:
bootloader `0x78000`, MBR params `0x7E000`, NFCPINS `0xFFFFFFFE`. Verify
each region by reading back, then test advertising, pairing and one full
DFU update **before closing the controller**. The full release image
(`release/v0.42/g5_completo_042.bin`) does all of this in one file.

Settings generation, if you want it:

```sh
nrfutil settings generate --family NRF52 \
  --application nrf52832_xxaa.hex --application-version 42 \
  --bootloader-version 3 --bl-settings-version 2 \
  --start-address 0x7F000 \
  --app-boot-validation VALIDATE_GENERATED_CRC settings.hex
```

## Later updates (Bluetooth DFU)

```sh
python tools/g5_build.py app --sdk ... --toolchain ... \
    --dfu-zip saida/g5_app_dfu.zip --key-file my_private_key.pem
python tools/g5_dfu.py saida/g5_app_dfu.zip
```

Or by hand:

```sh
nrfutil pkg generate --hw-version 52 --application-version 42 \
  --application nrf52832_xxaa.hex --sd-req 0xB7 \
  --app-boot-validation VALIDATE_GENERATED_CRC \
  --key-file my_private_key.pem g5_app_dfu.zip
```

No anti-rollback: `--application-version` may be any number, including
lower than the installed one. Transfer notes learned on the hardware:
confirmed writes, moderate PRN (this project used PRN 8); resending the
init packet restarts the transfer; if the connection drops, reconnect —
the bootloader resumes by offset/CRC.

## Host test

`tests/test_core.c` exercises the pure zone/button logic off-hardware.
Build it with a plain C compiler together with `app/g5_core.c` (adjusting
includes) and run it; it does not replace testing on the controller.

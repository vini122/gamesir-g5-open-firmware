# Release v0.42 — firmware aberto GameSir G5 / Open firmware for GameSir G5

## Português

Primeira release pronta para instalar, testada no hardware real. Inclui os três modos (padrão, PlayStation e Xbox) com pareamento separado, trackpad em quatro regiões, botões pelo chip USB, clique longo, LED colorido, desligar segurando Home e DFU livre sem anti-rollback.

### Downloads — o que é cada arquivo

| Arquivo | Descrição | Onde vai |
|---|---|---|
| `g5_completo_042.bin` | Imagem completa de 512 KiB: SoftDevice + aplicativo 0.42 + bootloader livre | SWD em `0x00000`, após ERASEALL |
| `s132_nrf52_6.1.1_softdevice.hex` | SoftDevice S132 6.1.1 da Nordic; sem ele o Bluetooth não sobe | SWD em `0x00000` |
| `g5_bootloader_livre.hex` | Bootloader livre, sem trava de rollback, DFU buttonless | SWD em `0x78000` |
| `g5_app_042.hex` / `g5_app_042.bin` | Aplicativo 0.42 | SWD em `0x26000` |
| `g5_app_dfu_042.zip` | Pacote DFU assinado para atualizar por Bluetooth sem abrir o controle | DFU BLE |
| `SHA256SUMS.txt` | Hashes SHA-256 para conferir os downloads antes de gravar | Conferência |

Primeira instalação em controle original exige abrir e usar SWD; o original tem APPROTECT e apagar não tem volta sem backup válido. No primeiro boot da imagem completa ele anuncia `Gamesir-G5-DFU`; instale o zip por DFU e ele passa a ligar normal. Atualizações seguintes são só pelo zip DFU.

Conhecido nesta release: B+ ainda pode reiniciar alguns aparelhos; modo PlayStation é via BLE/HoG sem rumble/lightbar/giroscópio; bateria real e mouse do trackpad vieram depois, na fonte atual do repositório.

## English

First ready-to-install release, tested on real hardware. It includes the three modes (default, PlayStation and Xbox) with separate pairing, a four-region touchpad, buttons recovered through the USB chip, long-press support, color LED, hold Home to power off, and free DFU with no anti-rollback.

### Downloads — what each file is

| File | Description | Where it goes |
|---|---|---|
| `g5_completo_042.bin` | Complete 512 KiB image: SoftDevice + 0.42 application + free bootloader | SWD at `0x00000`, after ERASEALL |
| `s132_nrf52_6.1.1_softdevice.hex` | Nordic S132 6.1.1 SoftDevice; Bluetooth will not start without it | SWD at `0x00000` |
| `g5_bootloader_livre.hex` | Free bootloader, no rollback lock, buttonless DFU | SWD at `0x78000` |
| `g5_app_042.hex` / `g5_app_042.bin` | 0.42 application | SWD at `0x26000` |
| `g5_app_dfu_042.zip` | Signed DFU package to update over Bluetooth without opening the controller | BLE DFU |
| `SHA256SUMS.txt` | SHA-256 hashes to verify downloads before flashing | Verification |

First installation on a stock controller requires opening it and using SWD; the stock firmware has APPROTECT enabled and erasing is irreversible without a valid backup. On first boot from the complete image it advertises `Gamesir-G5-DFU`; install the zip over DFU and it will then boot normally. Later updates only need the DFU zip.

Known in this release: B+ can still restart some units; PlayStation mode is BLE/HoG with no rumble, lightbar or gyroscope; real battery and touchpad mouse came later in the current repository source.

## Avisos / Notices

Firmware aberto por decisão do projeto: sem senha e sem anti-rollback. Não é produto oficial da GameSir, Sony ou Microsoft. Faça por sua conta e risco.

Open firmware by project decision: no password and no anti-rollback. Not an official GameSir, Sony or Microsoft product. Use at your own risk.

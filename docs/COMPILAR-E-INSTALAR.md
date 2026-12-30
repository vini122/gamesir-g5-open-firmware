# Compilar e instalar

**Português** · [English](BUILD-AND-INSTALL.md)

O guia mastigado, com as ferramentas prontas, está em
[FERRAMENTAS.md](FERRAMENTAS.md). Esta página é a referência. SDK e
toolchain são externos, obtidos nos fornecedores.

## Ferramentas e versões usadas

| Ferramenta | Versão |
|---|---|
| nRF5 SDK | 15.3.0 (`nRF5_SDK_15.3.0_59ac345`) |
| SoftDevice | S132 6.1.1 (FWID `0xB7`), vem no SDK |
| GNU Arm Embedded Toolchain | 10.3-2021.10 (`arm-none-eabi-gcc` 10.3.1) |
| micro-ecc | v1.0, compilado dentro do SDK |
| nrfutil | para pacotes DFU e settings |
| Gravador SWD | compatível com nRF52 (primeira instalação) |
| Cliente DFU BLE | nRF Connect ou equivalente (atualizações) |

## Preparar o SDK (uma vez)

1. Aponte o SDK para a toolchain em
   `components/toolchain/gcc/Makefile.posix` (Linux/macOS) ou
   `Makefile.windows` (Windows):
   `GNU_INSTALL_ROOT ?= <toolchain>/bin/`, `GNU_VERSION ?= 10.3.1`,
   `GNU_PREFIX ?= arm-none-eabi`. O caminho precisa terminar em `/bin/`.
2. Coloque o micro-ecc v1.0 em `external/micro-ecc/micro-ecc` e compile as
   bibliotecas `nrf52nf_armgcc` e `nrf52hf_armgcc` (o bootloader linka a
   `micro_ecc_lib_nrf52.a` hard-float).

## Compilar o aplicativo

Os Makefiles usam caminhos relativos à árvore do SDK, então copie o código
para dentro dela:

```sh
cp -R app <SDK>/examples/ble_peripheral/ble_app_g5
make -C <SDK>/examples/ble_peripheral/ble_app_g5/pca10040/s132/armgcc
# saída: .../armgcc/_build/nrf52832_xxaa.hex  (e .bin/.out)
```

Pontos do `sdk_config.h` que não podem regredir: clock LF em RC interno,
MTU 247, `NRF_SDH_BLE_VS_UUID_COUNT=2`, tabela de atributos GATT 3072
(modos PS4/Xbox), log UART desligado (o TX seria P0.06, que é o L1).

## Compilar o bootloader

```sh
cp -R bootloader <SDK>/examples/dfu/bootloader_g5_livre
make -C <SDK>/examples/dfu/bootloader_g5_livre/pca10040_ble/armgcc
# saída: .../armgcc/_build/nrf52832_xxaa_s132.hex
```

O bootloader é o `secure_bootloader` BLE do SDK com estas mudanças:

- `NRF_DFU_APP_DOWNGRADE_PREVENTION 0` e validação de versão do
  bootloader sempre aceita (`nrf_dfu_ver_validation.c`): **sem
  anti-rollback**, qualquer versão de aplicativo/bootloader entra.
- Entrada em DFU por buttonless/GPREGRET, sem botão físico; anúncio
  `Gamesir-G5-DFU`.
- Clock LF em RC interno (não há cristal de 32 kHz na placa).
- Trava de energia P0.30 alta como primeira ação do `main()`.
- Assinatura ECDSA continua exigida, com a chave pública de
  `bootloader/dfu_public_key.c`.

`bootloader/gcc_startup_nrf52_g5.S` é uma variante histórica de startup
que sobe o P0.30 já na primeira instrução do Reset_Handler; os Makefiles
atuais usam o startup do SDK e o P0.30 é levantado no início do `main()`
do bootloader e do aplicativo. Ela fica no repositório como referência.

## Chave de assinatura (leia antes de gravar)

Só a chave **pública** está neste repositório; a privada não é publicada.
Para você assinar os seus pacotes DFU:

```sh
nrfutil keys generate minha_chave_privada.pem
nrfutil keys display --key pk --format code minha_chave_privada.pem > dfu_public_key.c
```

Substitua `bootloader/dfu_public_key.c` pelo arquivo gerado, recompile o
bootloader e grave **esse** bootloader na primeira instalação por SWD.
Guarde a chave privada fora do repositório. Se você gravar o bootloader
com a chave pública daqui sem ter a privada correspondente, não conseguirá
assinar pacotes DFU aceitos por ele (a recuperação continua sendo por SWD).

## Primeira instalação (SWD, controle aberto)

Pré-requisitos: SoftDevice, bootloader (com a sua chave), aplicativo e
settings compilados e conferidos; fiação SWD testada com leitura de
IDCODE. Ver [HARDWARE-E-SWD.md](HARDWARE-E-SWD.md).

Gerar o settings do aplicativo:

```sh
nrfutil settings generate --family NRF52 \
  --application nrf52832_xxaa.hex --application-version 42 \
  --bootloader-version 3 --bl-settings-version 2 \
  --start-address 0x7F000 \
  --app-boot-validation VALIDATE_GENERATED_CRC settings.hex
```

Ordem de gravação (com a ferramenta do seu gravador; endereços no mapa de
flash do documento de hardware):

0. Opcional, antes de apagar: se quiser tentar backup do firmware
   oficial/de fábrica, faça agora pelo método avançado de dump com glitch
   no APPROTECT de
   [MarcoAbramo/wahoo-kickr-core-nrf52-firmware](https://github.com/MarcoAbramo/wahoo-kickr-core-nrf52-firmware)
   e confira flash completa + UICR (ver
   [HARDWARE-E-SWD.md](HARDWARE-E-SWD.md#backup-do-firmware-original-antes-de-apagar-opcional-avançado)).
   Por SWD comum o APPROTECT impede a leitura, e esse método não foi
   testado no G5.
1. Apagar o chip (`ERASEALL`). Sem um dump válido do passo 0, **isto
   apaga o firmware original para sempre** e libera a leitura.
2. Gravar o SoftDevice S132 em `0x00000`.
3. Gravar o bootloader em `0x78000`.
4. Gravar o aplicativo em `0x26000`.
5. Gravar o settings em `0x7F000` (sem settings válido, o bootloader sobe
   em modo DFU anunciando `Gamesir-G5-DFU` — também é um caminho válido:
   instale o aplicativo por DFU em seguida).
6. Conferir o UICR: bootloader `0x78000`, parâmetros do MBR `0x7E000`,
   NFCPINS `0xFFFFFFFE`.
7. Verificar cada região por leitura, religar e testar: anúncio com o
   nome do modo, pareamento, botões e uma atualização DFU completa
   **antes de fechar o controle**.

Se interromper a gravação do bootloader/SoftDevice, o controle pode ficar
sem anunciar: recuperação só por SWD, regravando as regiões. Cabo USB
ligado, fios firmes, não mexer durante a escrita.

Atualizar **só o bootloader** depois, sem tocar no resto: apague apenas as
páginas `0x78000`–`0x7DFFF`, grave o novo bootloader e verifique por
leitura; não toque em SoftDevice, aplicativo, `0x7E000` nem UICR. Apagar
o settings (`0x7F000`) força DFU no próximo ligar.

## Atualizações seguintes (Bluetooth DFU)

Gerar o pacote assinado do aplicativo:

```sh
nrfutil pkg generate --hw-version 52 --application-version 42 \
  --application nrf52832_xxaa.hex --sd-req 0xB7 \
  --app-boot-validation VALIDATE_GENERATED_CRC \
  --key-file minha_chave_privada.pem g5_app_dfu.zip
```

Enviar o pacote com um cliente DFU BLE da Nordic para o controle
conectado (serviço buttonless, em qualquer modo) ou para o anúncio
`Gamesir-G5-DFU`. Como não há anti-rollback, `--application-version` pode
ser qualquer número, inclusive menor que o instalado: voltar de versão é
permitido por decisão do projeto.

Observações de transferência aprendidas no hardware: use escritas com
confirmação e PRN moderado (o projeto usou PRN 8); reenviar o init packet
reinicia a transferência; se a conexão cair no meio, reconecte — o
bootloader retoma pelo offset/CRC já gravado.

## Teste de host

`tests/test_core.c` exercita a lógica pura de zonas/botões fora do
hardware. Compile com um compilador C comum junto de `app/g5_core.c`
(ajustando os includes) e rode; ele não substitui o teste no controle.

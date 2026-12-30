# Ferramentas — enviar DFU, compilar e gravar por SWD

**Português** · [English](TOOLS.md)

Este guia é o caminho mastigado, passo a passo, para as três coisas que
você vai fazer com este projeto:

1. **Enviar uma atualização por Bluetooth** (DFU) — o controle já tem o
   firmware aberto e você só quer trocar a versão. Não precisa abrir.
2. **Compilar** o código no seu computador e gerar o pacote de atualização.
3. **Gravar por SWD** — primeira instalação ou recuperação, com o controle
   aberto e um gravador ligado nos pads da placa. Aqui também ensinamos a
   **criar o seu gravador** com um ESP32 comum ou um M5StickC PLUS2.

Tudo funciona em **Windows, Linux e macOS**, com Python 3.10 ou mais novo.
As ferramentas ficam na pasta [`tools/`](../tools/).

> **Antes de tudo, o aviso que importa:** a primeira gravação por SWD
> apaga o firmware original para sempre. O chip tem a proteção de leitura
> (APPROTECT) ligada, então não existe backup do original **por SWD
> comum**. Quem quiser tentar preservar o firmware oficial antes de
> apagar pode estudar o dump avançado com glitch no APPROTECT de
> [MarcoAbramo/wahoo-kickr-core-nrf52-firmware](https://github.com/MarcoAbramo/wahoo-kickr-core-nrf52-firmware)
> (outro aparelho nRF52832, não testado no G5; ver
> [HARDWARE-E-SWD.md](HARDWARE-E-SWD.md#backup-do-firmware-original-antes-de-apagar-opcional-avançado)).
> Atualizar por Bluetooth depois disso é seguro e reversível (sem
> anti-rollback).

![Gravação por SWD: placa do G5 aberta ligada ao M5StickC PLUS2, alimentado por power bank](images/gravacao-swd-m5stick.webp)

## Preparar o Python (uma vez)

Instale o Python de <https://www.python.org/downloads/> (no Windows, marque
"Add python.exe to PATH"). Depois, na pasta do repositório:

```sh
pip install -r tools/requirements.txt
```

Isso instala o `bleak` (Bluetooth, para o DFU) e o `pyserial` (porta
serial, para a probe ESP32/M5Stick). Confira se está tudo certo:

```sh
python tools/g5_dfu.py --scan-only
```

Com o controle ligado por perto, ele deve achar `Gamesir-G5` (ou o nome do
modo atual: `Wireless Controller` / `Xbox Wireless Controller`) ou
`Gamesir-G5-DFU`. Se não achar nada: ligue o controle (Home), aproxime do
computador e confira se o Bluetooth do PC está ligado. No Linux, o usuário
precisa ter acesso ao adaptador Bluetooth (grupo `bluetooth`).

## 1. Enviar atualização por Bluetooth (DFU)

Você precisa de um **pacote DFU assinado** (`.zip`). A release pronta já
traz um; se você compilou o seu, o passo 2 abaixo gera o pacote.

```sh
python tools/g5_dfu.py release/v0.42/g5_app_dfu_042.zip
```

O que a ferramenta faz, sozinha:

1. Procura o controle em **modo normal** primeiro (qualquer um dos três
   modos) e pede para ele reiniciar em DFU pelo serviço buttonless.
2. Se ele já estiver anunciando `Gamesir-G5-DFU`, usa direto.
3. Envia o pacote com escritas confirmadas, mostrando a **porcentagem
   real** de bytes enviados.
4. Se a conexão cair no meio, reconecta e **retoma de onde parou**
   (offset/CRC do bootloader), até 5 tentativas.
5. No fim, confere se o controle voltou anunciando.

Desligue outros controles PlayStation/Xbox por perto durante o envio: os
nomes `Wireless Controller` e `Xbox Wireless Controller` são genéricos e a
ferramenta pode achar o aparelho errado.

Problemas comuns:

| Sintoma | O que fazer |
|---|---|
| Não acha o controle | Ligue com Home; ele desliga sozinho após 30 s sem conexão, então envie logo depois de ligar |
| Caiu no meio e não retoma | Rode o mesmo comando de novo: a retomada é pelo offset/CRC |
| Bootloader recusou o pacote | Assinatura de outra chave: o pacote precisa ser assinado com a chave cuja pública está no bootloader gravado |
| Achou outro controle | Desligue controles PS/Xbox próximos e repita |

## 2. Compilar no seu computador

Você precisa de três coisas instaladas (são grandes e da Nordic/ARM, por
isso não vêm no repositório):

| O quê | Versão | Onde |
|---|---|---|
| nRF5 SDK | 15.3.0 | site da Nordic Semiconductor (download gratuito) |
| GNU Arm Embedded Toolchain | 10.3-2021.10 | site da Arm |
| micro-ecc | v1.0 | GitHub `kmackay/micro-ecc` (só para o bootloader) |
| nrfutil | recente | `pip install nrfutil` (pacote DFU e settings) |
| make | qualquer | Windows: MSYS2/Chocolatey/GnuWin32; Linux/macOS já vem |

Confira o que a ferramenta enxerga, antes de compilar:

```sh
python tools/g5_build.py --check --sdk CAMINHO_DO_SDK --toolchain CAMINHO_DA_TOOLCHAIN
```

Ela diz, em português claro, o que falta. Depois compile:

```sh
# só o aplicativo (o normal para atualizar por DFU)
python tools/g5_build.py app --sdk CAMINHO_DO_SDK --toolchain CAMINHO_DA_TOOLCHAIN

# aplicativo + bootloader
python tools/g5_build.py tudo --sdk CAMINHO_DO_SDK --toolchain CAMINHO_DA_TOOLCHAIN
```

A ferramenta copia o código para dentro da árvore do SDK (os Makefiles
usam caminhos relativos), aponta o SDK para a sua toolchain, compila com o
log na tela e deixa `g5_app.hex/.bin` (e `g5_bootloader.hex/.bin`) na pasta
`saida/`.

### Gerar o pacote DFU assinado

O bootloader exige pacote assinado (ECDSA P-256), mas aceita qualquer
versão. A chave privada é **sua**: gere uma vez e guarde fora do
repositório.

```sh
nrfutil keys generate minha_chave_privada.pem
nrfutil keys display --key pk --format code minha_chave_privada.pem > dfu_public_key.c
```

Se você gravar o bootloader da release, ele espera a chave do autor; para
assinar com a sua, substitua `bootloader/dfu_public_key.c` pelo arquivo
gerado, recompile o bootloader e grave esse bootloader por SWD uma vez.
Daí em diante:

```sh
python tools/g5_build.py app --sdk ... --toolchain ... \
    --dfu-zip saida/g5_app_dfu.zip --key-file minha_chave_privada.pem \
    --app-version 43
python tools/g5_dfu.py saida/g5_app_dfu.zip
```

Detalhes de compilação e dos pontos que não podem regredir (clock RC,
MTU, tabela GATT): [COMPILAR-E-INSTALAR.md](COMPILAR-E-INSTALAR.md).

## 3. Gravar por SWD (primeira instalação / recuperação)

Aqui o controle está **aberto** e um gravador SWD está ligado nos quatro
pads da placa. Da esquerda para a direita, olhando o lado do chip:
**CLK, DIO, GND, VDD** — os três primeiros pads são redondos e o
quarto, VDD, é quadrado. Ligue **só CLK, DIO e GND**; o VDD é só referência
(sense) e neste projeto não foi ligado — o controle é alimentado pelo
cabo USB. Nunca 5 V nos pads: a lógica é 3,3 V.

![Placa do GameSir G5 na horizontal com os pads SWD marcados: CLK, DIO, GND e VDD quadrado (não ligar)](images/placa-swd-marcada.png)

```text
Pads SWD (esquerda -> direita, lado do chip):
  o       o       o       []
 CLK     DIO     GND      VDD (quadrado, não ligar)
  1       2       3        4
```

Os três primeiros pads são redondos; o quarto, **VDD**, é quadrado.


Fotos da placa inteira e do M5Stick ligado, tabela de pinos e diagramas
de cada gravador: [HARDWARE-E-SWD.md](HARDWARE-E-SWD.md).

### Passo 0 — conferir sem gravar nada

Sempre comece lendo. O IDCODE do chip tem que responder `0x2BA01477`:

```sh
python tools/g5_swd.py check --probe openocd-cmsis-dap
python tools/g5_swd.py check --probe pyocd
python tools/g5_swd.py check --probe esp32-serial --port COM5
```

Se não responder, pare: revise fios, GND comum e alimentação pelo USB.
Não tente apagar no escuro.

### Qual gravador usar

| Você tem | `--probe` | Precisa instalar |
|---|---|---|
| J-Link | `openocd-jlink` ou `jlink` | OpenOCD ou J-Link Commander |
| CMSIS-DAP / DAPLink / Black Magic | `openocd-cmsis-dap` ou `pyocd` | OpenOCD ou `pip install pyocd` |
| Raspberry Pi Pico/Pico 2 com Debugprobe | `openocd-cmsis-dap` ou `pyocd` | firmware Debugprobe no Pico |
| ST-Link (original ou clone) | `openocd-stlink` | OpenOCD |
| Nordic Command Line Tools | `nrfjprog` | nrfjprog |
| ESP32 comum ou M5StickC PLUS2 | `esp32-serial` | firmware da probe (abaixo) + `pip install pyserial` |

Se a leitura oscilar, baixe o clock: `--velocidade 100` (kHz).

### Gravar a imagem completa da release (caminho mais simples)

```sh
python tools/g5_swd.py flash --probe openocd-cmsis-dap \
    --imagem-completa release/v0.42/g5_completo_042.bin --apagar-original
```

A imagem completa já traz SoftDevice + aplicativo + bootloader nos
endereços certos. No primeiro ligar ela anuncia `Gamesir-G5-DFU`:
instale o pacote DFU da release (passo 1) e o controle passa a ligar
normal. Teste anúncio, pareamento e uma atualização DFU **antes de fechar
o controle**.

### Gravar por regiões (compilou você mesmo)

```sh
python tools/g5_swd.py flash --probe pyocd \
    --softdevice CAMINHO/s132_nrf52_6.1.1_softdevice.hex \
    --bootloader saida/g5_bootloader.hex \
    --app saida/g5_app.hex \
    --apagar-original
```

Endereços: SoftDevice `0x00000`, aplicativo `0x26000`, bootloader
`0x78000`, settings `0x7F000` (opcional: sem settings válido ele sobe em
DFU, que também serve). Para atualizar **só uma região** sem apagar o
resto, use `--sem-apagar` e informe só aquela região.

Sem `--apagar-original` a ferramenta se recusa a apagar — é a trava para
ninguém apagar o original sem querer. Com `--dry-run` ela só mostra os
comandos que rodaria.

## Criar o seu gravador SWD com ESP32 ou M5StickC PLUS2

Não tem gravador comercial? Um ESP32 comum (placa de desenvolvimento) ou
um M5StickC PLUS2 vira gravador SWD com o firmware que está em
[`tools/esp32-swd-probe/`](../tools/esp32-swd-probe/). É a mesma base de
código para os dois — o M5StickC PLUS2 **é** um ESP32 com tela e bateria;
o que muda é a compilação (placa e pinos), não o protocolo.

![Placa do GameSir G5 ligada ao M5StickC PLUS2 com marcações: CLK, DIO, GND e VDD quadrado (não ligar); G36/G25 para CLK, G26 para DIO e GND para GND](images/m5stick-swd-marcado.webp)

### Ligação

```text
M5StickC PLUS2              GameSir G5
G25 (rótulo G36/G25) -----> CLK
G26 ----------------------> DIO
GND ----------------------> GND
                            VDD: não ligar

ESP32 genérico              GameSir G5
GPIO18 -------------------> CLK
GPIO19 -------------------> DIO
GND ----------------------> GND
                            VDD: não ligar
```

O rótulo `G36/G25` do M5Stick é o mesmo pino físico: G36 é só entrada no
ESP32, quem gera o clock é o **G25**. Alimente o controle pelo cabo USB
(ou power bank, como na foto do topo) e o ESP32/M5Stick pelo USB dele.
GND dos dois sempre comum.

### Gravar o firmware da probe

Com [PlatformIO](https://platformio.org/) instalado:

```sh
cd tools/esp32-swd-probe
pio run -e esp32dev -t upload        # ESP32 genérico
pio run -e m5stickc-plus2 -t upload  # M5StickC PLUS2
```

Ou abra `src/main.cpp` na Arduino IDE, escolha a placa ESP32/M5StickC
PLUS2 e grave. Para usar outros pinos, compile com
`-DG5_SWCLK_PIN=XX -DG5_SWDIO_PIN=YY` (evite pinos de strapping/boot,
flash e PSRAM da sua placa).

### Usar a probe

Descubra a porta serial (Windows: Gerenciador de Dispositivos, ex. `COM5`;
Linux: `/dev/ttyUSB0`; macOS: `/dev/cu.usbserial-*`) e:

```sh
python tools/g5_swd.py check --probe esp32-serial --port COM5
python tools/g5_swd.py flash --probe esp32-serial --port COM5 \
    --imagem-completa release/v0.42/g5_completo_042.bin --apagar-original
```

A probe fala um protocolo de texto simples a 115200 (`PING`, `IDCODE`,
`READ`, `WRITE`, `ERASEALL CONFIRM`, `RESET`) — dá para testar no monitor
serial: mande `IDCODE` e ela responde `OK 2BA01477` se os fios estiverem
certos. Ela se recusa a apagar se o IDCODE não for o esperado.

> A probe ESP32/M5Stick é a opção "faça você mesmo": funciona por
> bit-bang, devagar e conservadora de propósito. Se você for gravar
> muitas vezes, um J-Link ou CMSIS-DAP comercial é mais rápido e robusto.
> Em qualquer opção, o procedimento é o mesmo: IDCODE primeiro, fios
> firmes, não mexer durante a escrita, verificar por leitura.

## Recuperação rápida

| Situação | Caminho |
|---|---|
| Anuncia `Gamesir-G5-DFU` | Envie o pacote DFU (passo 1), sem abrir |
| Anuncia o nome do modo, mas o app está quebrado | Envie o pacote DFU pelo buttonless (passo 1) |
| Não anuncia nada | SWD: `check`, depois gravar imagem completa |
| Gravou e o Bluetooth não sobe | Faltou o SoftDevice: regrave a imagem completa (ele já vem dentro) |
| Aparelho errado no DFU | Desligue controles PS/Xbox próximos |

## Resumo dos comandos

```sh
pip install -r tools/requirements.txt
python tools/g5_dfu.py --scan-only
python tools/g5_dfu.py release/v0.42/g5_app_dfu_042.zip
python tools/g5_build.py --check --sdk ... --toolchain ...
python tools/g5_build.py app --sdk ... --toolchain ... --dfu-zip saida/g5_app_dfu.zip --key-file minha_chave_privada.pem
python tools/g5_swd.py check --probe openocd-cmsis-dap
python tools/g5_swd.py flash --probe openocd-cmsis-dap --imagem-completa release/v0.42/g5_completo_042.bin --apagar-original
```

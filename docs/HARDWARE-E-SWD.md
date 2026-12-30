# Hardware e SWD — GameSir G5

**Português** · [English](HARDWARE-AND-SWD.md)

## Placa

- MCU principal: **Nordic nRF52832 QFAA** (512 KB de flash, 64 KB de RAM),
  SoftDevice **S132 6.1.1**.
- **Não há cristal de 32 kHz** na placa: o clock de baixa frequência é o
  **RC interno** com calibração (`NRF_SDH_CLOCK_LF_SRC=0`,
  `RC_CTIV=16`, `RC_TEMP_CTIV=2`, `LF_ACCURACY=1`), no aplicativo e no
  bootloader. Configurar XTAL faz o controle nem anunciar.
- Segundo chip (USB/IAP, 8051) cuida do USB e de parte dos botões/LEDs,
  falando com o nRF52832 por UART.
- Sem motor de vibração.

![Placa inteira do GameSir G5 aberta: chip principal, chip USB e pads SWD destacados](images/placa-inteira.webp)

## Mapa de flash

| Região | Endereço | Observação |
|---|---|---|
| MBR + SoftDevice S132 | `0x00000`–`0x25FFF` | não apagar ao atualizar só o app |
| Aplicativo | `0x26000` | linker: FLASH `0x26000`, RAM `0x20003000` |
| Modo persistido (padrão/PS4/Xbox) | `0x6F000` | página própria, DFU não apaga |
| Log de diagnóstico | `0x70000`–`0x74FFF` | persistente, leitura por BLE |
| Bootloader DFU | `0x78000`–`0x7DFFF` | 6 páginas de 4 KiB |
| Parâmetros do MBR | `0x7E000` | |
| Settings do bootloader | `0x7F000` | CRC/validação do aplicativo |

UICR esperado:

- `0x10001014` (bootloader) = `0x78000`
- `0x10001018` (parâmetros do MBR) = `0x7E000`
- `0x1000120C` (NFCPINS) = `0xFFFFFFFE` — libera P0.09/P0.10 como GPIO;
  sem isso o direcional baixo/esquerda morre. O aplicativo também corrige
  isso na inicialização.

## Pinos

Botões são ativos em nível baixo, com pull-up, salvo indicação contrária.

| Função | Pino | Observação |
|---|---|---|
| L1 / R1 | P0.06 / P0.07 | |
| L2 / R2 | P0.04 / P0.05 | gatilhos digitais |
| Direcional cima/direita/baixo/esquerda | P0.08 / P0.11 / P0.09 / P0.10 | P0.09/P0.10 exigem NFCPINS desligado |
| Botões 1/2/3/4 | P0.12 / P0.13 / P0.14 / P0.15 | cuidado: no original há TWI0 em P0.14/P0.15 |
| Clique do analógico (L5) | P0.26 | |
| Home | P0.28 | segurar 3 s desliga; Home+1/2/3 por 5 s troca o modo |
| Paddles | P0.24 / P0.23 / P0.22 / P0.21 | P0.21 é o B+, ver defeito conhecido |
| R5 | P0.27 | |
| Analógico X / Y | AIN1/P0.03 / AIN0/P0.02 | SAADC, um canal por vez |
| Trackpad | SCL P0.20, SDA P0.19, IRQ P0.18 | I2C por bit-bang, endereço de escrita `0x20` |
| UART do chip USB | RX P0.16 (pull-up), TX P0.17 | 115200, sem flow control |
| Controle do chip USB | P0.00 alto, P0.01 baixo no boot | manter assim no uso normal |
| Trava de energia | P0.30 | saída alta desde o início; baixar desliga |
| Carga | P0.29 | polaridade ainda a confirmar no hardware |
| Bateria | AIN7/P0.31 (provável) | leitura real ainda não implementada |

### Botões que vêm do chip USB (UART)

Select, Start, Mode, bateria, turbo, mouse e L4/R4 **não** são GPIO do
nRF52832. O chip USB manda frames `A7 7A 02 [lo] [hi] [CRC8]` com um
estado virtual de 16 bits (CRC8 polinômio refletido `0x8C`, só sobre o
payload). No sentido contrário, o nRF manda a cada ~100 ms o frame
`A6 6A 02 [LED] [estado] [CRC8]`: bits 0–3 são os quatro LEDs do topo e
bits 4–6 são os canais de cor do LED do Home (verde `0x10`, azul `0x20`,
vermelho `0x40`; combinações fazem roxo, ciano, amarelo, branco).

Não dirija P0.16/P0.17 como GPIO comum: foi exatamente isso (varredura de
LED nas primeiras versões) que injetava lixo no chip USB e matava esses
botões.

## Abrir o controle e ligar o SWD

1. Desligue o controle e desconecte o cabo USB. Abra a carcaça com
   cuidado com os flexíveis (trackpad) e com a bateria — não fure nem
   dobre a bateria.
2. Localize os **quatro pads SWD** na placa. Olhando o lado do chip, da
   esquerda para a direita: **CLK, DIO, GND, VDD**. Os três primeiros
   pads são **redondos** e o quarto (**VDD**) é **quadrado**.

![Placa do GameSir G5 na horizontal com os pads SWD marcados: CLK, DIO, GND e VDD quadrado (não ligar)](images/placa-swd-marcada.png)

```text
Pads SWD (esquerda -> direita, lado do chip):
  o       o       o       []
 CLK     DIO     GND      VDD (quadrado, não ligar)
  1       2       3        4
```

Os três primeiros pads são redondos; o quarto, **VDD**, é quadrado.


3. Ligue somente `CLK`, `DIO` e `GND` ao gravador. O pad `VDD` é apenas
   referência de tensão/sense para gravadores que tenham essa entrada; no
   procedimento usado neste projeto ele **não foi ligado** e o controle foi
   alimentado pelo cabo USB. Nunca alimente a placa com 5 V pelo pad e
   nunca ligue 5 V em CLK/DIO: o nRF52832 trabalha com lógica de 3,3 V.
4. Fios curtos, firmes e com GND comum. Mau contato durante a gravação já
   causou falhas no meio da escrita neste projeto; confira continuidade
   antes de apagar qualquer coisa.
5. Com o controle alimentado (USB), faça primeiro só uma **leitura**: o
   IDCODE do nRF52832 deve responder (`0x2BA01477`). Se não responder,
   pare e revise fiação/alimentação — não tente apagar no escuro.

### Diagrama geral

```text
Gravador SWD                         GameSir G5 (pads, esquerda -> direita)
------------                         ---------------------------------------
SWCLK  ----------------------------> CLK
SWDIO  ----------------------------> DIO
GND    ----------------------------> GND
VTref/VDD sense (opcional) - - - - > VDD   (somente sense; não alimentar)
5 V    ---- NÃO LIGAR ------------X  nenhum pad
```

Alimente o controle pelo cabo USB durante a leitura/gravação, salvo se o
seu gravador e o seu procedimento tiverem sido validados para alimentar a
placa em 3,3 V com corrente suficiente. Não ligue duas fontes ao mesmo
tempo sem saber como elas se comportam.

## Opções de gravador SWD

Todas as opções abaixo precisam falar **SWD** (não apenas JTAG), trabalhar
com lógica de 3,3 V e conseguir executar `ERASEALL`/apagar e gravar o
nRF52832. Antes de apagar, confirme IDCODE e, se a ferramenta permitir,
leia os registradores/regiões sem escrever nada.

### Caso usado neste projeto: M5StickC PLUS2 (ESP32)

![Placa do GameSir G5 ligada ao M5StickC PLUS2 com marcações: CLK, DIO, GND e VDD quadrado (não ligar); G36/G25 para CLK, G26 para DIO e GND para GND](images/m5stick-swd-marcado.webp)

![Gravação por SWD: placa do G5 aberta ligada ao M5StickC PLUS2, alimentado por power bank](images/gravacao-swd-m5stick.webp)

Criar o gravador e usar a ferramenta, passo a passo: [FERRAMENTAS.md](FERRAMENTAS.md).

O autor usou um **M5StickC PLUS2** transformado em gravador SWD por
firmware próprio, controlado por uma página local na rede. A ligação que
funcionou foi:

```text
M5StickC PLUS2                       GameSir G5
--------------                       ----------
G26  ------------------------------> DIO
G36/G25 (CLK do firmware usado) ----> CLK
GND  ------------------------------> GND
VDD do pad -------------------------  não ligar
```

O controle ficou alimentado pelo USB. O probe confirmou IDCODE
`0x2BA01477` antes do apagamento. Se você reproduzir esse caminho, o
firmware do ESP32 precisa implementar SWD por bit-bang/GPIO com tempos
conservadores, leitura de IDCODE, apagamento, escrita em flash com
verificação por leitura e retomada/recuperação quando um fio falhar. Não
use pinos de strapping/boot do ESP32 sem conferir a placa específica, e
não exponha a página de controle fora da rede local.

### ESP32 genérico

Uma placa ESP32 comum também pode virar gravador SWD com firmware próprio
(bit-bang em dois GPIOs) ou com um projeto de probe compatível com a sua
placa. Escolha dois GPIOs livres de 3,3 V, um para `SWCLK` e outro para
`SWDIO`, ligue GND comum e deixe o VDD do G5 desligado/somente sense.

```text
ESP32 (exemplo de nomes; confira sua placa)
GPIO_SWCLK -------------------------> CLK
GPIO_SWDIO -------------------------> DIO
GND --------------------------------> GND
3V3/5V -----------------------------  não ligar ao pad VDD
```

Evite GPIOs ligados a flash, PSRAM, USB, boot/strapping ou a periféricos da
placa. Comece com clock SWD baixo (por exemplo dezenas/centenas de kHz) e
só aumente depois de leituras estáveis. ESP32 não é um gravador SWD
“pronto de fábrica”: sem firmware de probe, ele não grava o nRF52.

### J-Link

Opção comercial mais direta para nRF52. Ligue `SWCLK`, `SWDIO` e `GND`;
`VTref` pode ir ao pad VDD apenas como referência de tensão, se o modelo
assim exigir. Não use a saída de alimentação do J-Link para o pad sem
confirmar tensão/corrente e sem desligar o USB do controle.

```text
J-Link SWCLK -> CLK
J-Link SWDIO -> DIO
J-Link GND   -> GND
J-Link VTref -> VDD (opcional, somente sense)
```

Ferramentas típicas: J-Link Commander, nrfjprog/Nordic Command Line Tools
ou OpenOCD, conforme o modelo e a licença.

### CMSIS-DAP / DAPLink

Probes CMSIS-DAP (incluindo placas DAPLink e Black Magic Probe em modo
compatível) funcionam com OpenOCD/pyOCD quando suportam nRF52832 e
`ERASEALL`. Ligue pelos nomes impressos na probe:

```text
CMSIS-DAP SWCLK -> CLK
CMSIS-DAP SWDIO -> DIO
CMSIS-DAP GND   -> GND
CMSIS-DAP VTref -> VDD (opcional, somente sense)
```

Confira se a probe não está em modo somente JTAG e se o nível lógico é
3,3 V. Alguns firmwares DAPLink antigos têm limites de velocidade/buffer;
reduza o clock SWD se a leitura do IDCODE oscilar.

### ST-Link

Um ST-Link (original ou clone) pode falar SWD com o nRF52832 via OpenOCD,
mas ele foi feito para STM32: confirme suporte da sua versão/clone, nível
de 3,3 V e comportamento do pino de alimentação. Não ligue o pino `3.3V`
do ST-Link ao G5 enquanto o controle estiver alimentado por USB.

```text
ST-Link SWCLK -> CLK
ST-Link SWDIO -> DIO
ST-Link GND   -> GND
ST-Link 3.3V  -> não ligar (ou somente sense se o clone tiver VTref)
```

Se o OpenOCD identificar o alvo mas falhar ao apagar/gravar, reduza o
clock e teste outro gravador antes de insistir: clones variam muito.

### Raspberry Pi Pico / Pico 2 com Debugprobe

Um Raspberry Pi Pico ou Pico 2 com firmware **Debugprobe** vira uma probe
CMSIS-DAP. Na pinagem padrão do Debugprobe:

```text
Pico GP2 (SWCLK) -> CLK
Pico GP3 (SWDIO) -> DIO
Pico GND         -> GND
Pico VSYS/3V3    -> não ligar ao pad VDD
```

Os pinos UART do Debugprobe (GP4/GP5) são opcionais e não são o SWD do G5.
Use OpenOCD/pyOCD com interface CMSIS-DAP. Atualize o firmware Debugprobe
antes e confirme a pinagem da versão instalada, porque projetos derivados
podem mudar os GPIOs.

## Checklist antes de apagar

- [ ] Foto/pads conferidos: CLK, DIO, GND (redondos) e VDD (quadrado), da esquerda para a direita.
- [ ] Somente CLK/DIO/GND ligados; VDD sem alimentação.
- [ ] Controle alimentado de forma estável pelo USB.
- [ ] IDCODE lido como `0x2BA01477` mais de uma vez.
- [ ] Backup do original decidido: ou dump avançado feito e conferido
      (seção abaixo), ou ciência de que apagar é sem volta.
- [ ] SoftDevice, bootloader, aplicativo e settings conferidos.
- [ ] Chave DFU decidida: bootloader da release ou bootloader recompilado
      com a sua chave pública.
- [ ] Tempo e fios firmes para concluir sem mexer no controle.

### Backup do firmware original antes de apagar (opcional, avançado)

Por SWD comum não há backup: o firmware original tem **APPROTECT
ligado** e a leitura da flash/UICR é bloqueada.

Quem quiser tentar preservar o firmware oficial/de fábrica **antes** do
primeiro `ERASEALL` pode estudar o projeto
[MarcoAbramo/wahoo-kickr-core-nrf52-firmware](https://github.com/MarcoAbramo/wahoo-kickr-core-nrf52-firmware).
Ele documenta, para outro aparelho com nRF52832 (Wahoo KICKR CORE), um
gravador ESP32 com **glitch de tensão no APPROTECT** para despejar
(dump) a flash e a UICR, além de regravar depois. É a referência indicada
aqui para quem faz questão de tentar o backup antes de apagar.

Limites importantes:

- **Não foi testado no GameSir G5 neste projeto.** A placa, os pads, a
  alimentação e o ponto de glitch (DEC1) do G5 precisam ser conferidos no
  hardware real; não copie a fiação do KICKR CORE no escuro.
- Não é a mesma coisa que a probe SWD comum de
  [`tools/esp32-swd-probe/`](../tools/esp32-swd-probe/): ela lê IDCODE,
  apaga e grava, mas **não** faz glitch nem lê firmware protegido.
- Glitch pode falhar repetidamente e pode danificar/bricar o aparelho.
  Sucesso no outro aparelho não garante sucesso no G5.
- Se tentar: faça o dump **antes** de qualquer `ERASEALL`, salve a flash
  completa (512 KiB) e a UICR (4 KiB), repita a leitura e compare
  tamanho/hash das cópias. Guarde o dump só para você: é firmware
  proprietário e pode conter dados do aparelho; não publique nem
  redistribua.
- Só considere que existe volta se o dump estiver completo e conferido.
  Se o dump falhar, a decisão continua a mesma: apagar é sem volta.

### O ponto sem volta

Sem um dump válido pelo método avançado acima, o primeiro `ERASEALL`
apaga o original para sempre e libera a leitura do chip. Só faça isso
com SoftDevice, bootloader, aplicativo e settings já compilados e
conferidos, e com tempo para concluir a gravação sem interrupção. O
passo a passo de gravação está em
[COMPILAR-E-INSTALAR.md](COMPILAR-E-INSTALAR.md).

### Recuperação

- Se o aplicativo anunciar `Gamesir-G5-DFU` (ou o nome do modo), dá para
  recuperar/atualizar por Bluetooth, sem abrir.
- Se nada anunciar (bootloader ou SoftDevice corrompidos, aplicativo que
  trava antes de anunciar), a recuperação é por SWD, regravando as regiões
  do mapa acima. Por isso: guarde o gravador e não feche o controle antes
  de testar anúncio, pareamento e uma atualização DFU completa.

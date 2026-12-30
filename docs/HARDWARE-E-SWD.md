# Hardware e SWD — GameSir G5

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
   esquerda para a direita: **CLK, DIO, GND, VDD**.
3. Ligue o gravador: `CLK→SWCLK`, `DIO→SWDIO`, `GND→GND`. O pad VDD serve
   como referência/sense; no procedimento usado neste projeto o controle
   foi alimentado pelo cabo USB e o VDD **não** foi ligado como fonte.
   Nunca alimente a placa com 5 V pelo pad.
4. Fios curtos e firmes. Mau contato durante a gravação já causou falhas
   no meio da escrita neste projeto; confira continuidade antes de apagar
   qualquer coisa.
5. Com o controle alimentado (USB), faça primeiro só uma **leitura**:
   o IDCODE do nRF52832 deve responder (`0x2BA01477`). Se não responder,
   pare e revise fiação/alimentação — não tente apagar no escuro.

### O ponto sem volta

O firmware original tem **APPROTECT ligado**: não dá para ler nem fazer
backup dele. O primeiro `ERASEALL` apaga o original para sempre e libera
a leitura do chip. Só faça isso com SoftDevice, bootloader, aplicativo e
settings já compilados e conferidos, e com tempo para concluir a gravação
sem interrupção. O passo a passo de gravação está em
[COMPILAR-E-INSTALAR.md](COMPILAR-E-INSTALAR.md).

### Recuperação

- Se o aplicativo anunciar `Gamesir-G5-DFU` (ou o nome do modo), dá para
  recuperar/atualizar por Bluetooth, sem abrir.
- Se nada anunciar (bootloader ou SoftDevice corrompidos, aplicativo que
  trava antes de anunciar), a recuperação é por SWD, regravando as regiões
  do mapa acima. Por isso: guarde o gravador e não feche o controle antes
  de testar anúncio, pareamento e uma atualização DFU completa.

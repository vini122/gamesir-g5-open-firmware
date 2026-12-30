# Firmware aberto para GameSir G5

**Português** · [English](README.en.md)

Firmware alternativo, escrito do zero a partir da análise do hardware e do
comportamento do firmware original, para o controle **GameSir G5**
(Nordic **nRF52832**, Bluetooth Low Energy).

Versão atual do código neste repositório: **0.47**.

> **Descrição / Description:** Firmware aberto para o GameSir G5 — modos
> GameSir/PS4/Xbox, bateria real, trackpad em quatro botões, LED colorido
> e atualização livre por Bluetooth. · Open firmware for the GameSir G5 —
> GameSir/PS4/Xbox modes, real battery level, four-button trackpad,
> color LED, and free Bluetooth updates.

> **Aviso importante:** instalar este firmware exige abrir o controle e
> gravar pela interface SWD na primeira vez. O firmware original tem a
> proteção de leitura (APPROTECT) ligada, portanto **não é possível fazer
> backup do original por SWD comum**. Quem quiser tentar preservar o
> firmware de fábrica antes de apagar pode estudar o método avançado de
> dump com glitch no APPROTECT do projeto
> [MarcoAbramo/wahoo-kickr-core-nrf52-firmware](https://github.com/MarcoAbramo/wahoo-kickr-core-nrf52-firmware)
> (ESP32 + circuito de glitch, feito para outro aparelho com nRF52832;
> **não testado no G5** e com risco próprio). Sem um dump válido e
> conferido, depois de apagado não há volta para o firmware de fábrica.
> Faça por sua conta e risco: gravação interrompida pode deixar o
> controle sem ligar, recuperável só por SWD. Isto não é um produto
> oficial da GameSir. Veja
> [backup antes de apagar](docs/HARDWARE-E-SWD.md#backup-do-firmware-original-antes-de-apagar-opcional-avançado).

O repositório contém o **código-fonte, a documentação e uma release pronta**
(`release/v0.42/`): imagem completa, SoftDevice S132, bootloader livre,
aplicativo 0.42 e pacote DFU assinado, com hashes e notas de release —
chegar e instalar. A release pronta continua sendo a **v0.42**; o
código-fonte em `app/` já é o da **0.47** (novidades abaixo), ainda sem
release pronta própria. Também há **ferramentas prontas** em `tools/` para
enviar DFU por Bluetooth, compilar e gravar por SWD (inclusive criar o
seu gravador com ESP32/M5StickC PLUS2), ensinadas passo a passo em
[docs/FERRAMENTAS.md](docs/FERRAMENTAS.md). SDK e toolchain da Nordic/ARM
não vêm aqui dentro, de propósito.

## O que já funciona

Testado no hardware real (Windows, Bluetooth):

- **Analógico** com filtro e zona morta, **direcional** (hat de 8 direções,
  incluindo diagonais).
- **Botões físicos**: L1/L2/R1/R2, botões 1–4, clique do analógico,
  Home, paddles traseiros (L4/R4/L5/R5).
- **Select, Start, Mode, bateria, turbo e mouse**: esses botões não chegam
  ao nRF52832 por GPIO — eles vêm do chip USB secundário por UART
  (115200, RX=P0.16, TX=P0.17, frames `A7 7A`). O parser está implementado
  e todos respondem, inclusive **clique longo**.
- **Trackpad** dividido em quatro regiões X (esquerda), Y (cima),
  B (direita) e A (baixo), sem zona morta entre elas: um botão por região,
  decisão na primeira amostra e trava até soltar.
- **Mapeamento SDL** igual ao do firmware original no Windows
  (`a:b16, b:b19, back:b10, start:b11, guide:b12, paddles b24–b27` etc.).
- **LED do Home** comandado pelo frame `A6 6A` para o chip USB:
  sequência de cores em gradiente ao ligar (transição suave até a cor do
  modo, mesmo se conectar no meio), cor fixa quando conectado e piscando
  quando desconectado, como no original.
- **Segurar Home por 3 s desliga** o controle (sequência de desligamento
  do original), entrando em SYSTEMOFF e acordando no Home, sem reset.
- **Desliga sozinho após 30 s sem conexão** e após **3 minutos sem
  atividade** (botões/direcional/trackpad/analógico zeram o contador).
- **Ligar só com toque longo**: segurar o Home por 2 s; um pique curto não
  liga. **Plugar o carregador desligado só carrega**, sem ligar nem
  anunciar Bluetooth (1º LED do topo piscando); toque longo liga plugado.
- **Bateria real**: leitura do VBAT (AIN7/P0.31) 1×/s com filtro,
  porcentagem calibrada no hardware e serviço BAS atualizado (não é mais
  100 fixo); LEDs do topo mostram o nível ao ligar e ao plugar/desplugar,
  e atualização DFU com bateria crítica sem carga é adiada.
- **Três modos de identidade**, trocados segurando Home + número por 5 s
  (ao ligar ou já ligado; o controle reinicia no modo escolhido e o modo
  fica gravado em flash):

  | Combo | Modo | Nome BLE | VID:PID | Cor do Home |
  |---|---|---|---|---|
  | Home+1 | Padrão | `Gamesir-G5` | 05AC:057A | ciano |
  | Home+2 | PlayStation | `Wireless Controller` | 054C:09CC | azul |
  | Home+3 | Xbox | `Xbox Wireless Controller` | 045E:0B13 | verde |
  | Home+4 | reservado | — | — | — |

  Cada modo tem **endereço BLE (MAC) e IRK próprios e pareamento (bond)
  guardado separadamente**: dá para parear os três modos no mesmo PC, um
  de cada vez, e depois trocar de modo sem excluir o dispositivo nem
  parear de novo.
- **Atualização por Bluetooth (DFU buttonless)** depois da primeira
  instalação por SWD, com bootloader **sem trava de rollback**: qualquer
  versão de aplicativo é aceita, inclusive voltar para uma versão antiga.
- **Log de diagnóstico persistente** em flash, legível por BLE (serviço
  estilo Nordic UART), presente em todos os modos junto com o DFU.

## O que foi restaurado do original

Coisas que o firmware de fábrica fazia e foram reproduzidas:

- Identidade padrão `Gamesir-G5` 05AC:057A e o relatório HID do original
  (o defeito de Report Reference ID 0 do original, que fazia o Windows
  descartar o controle, **não** foi reproduzido: aqui o ID é válido).
- Botões virtuais vindos do chip USB por UART (select/start/mode/bateria/
  turbo/mouse/L4/R4) e o frame periódico `A6 6A` de LED/estado.
- LEDs do topo acendendo conforme o botão, LED do Home por modo,
  piscando desconectado e fixo conectado.
- Trava de energia em P0.30, sequência de desligamento pelo Home,
  pinos P0.00/P0.01 de controle do chip USB no boot.
- Mapeamento de botões/eixos igual ao SDL do original.

## O que mudou em relação ao original

- Trackpad como quatro botões X/Y/B/A sem zona morta (o original tinha
  zonas configuráveis e modo mouse).
- Modos PlayStation/Xbox por Home+2/Home+3 (o original não tinha).
- Gradiente de cores fluido ao ligar (4 s); cores por modo
  (ciano/azul/verde).
- Bateria real no BAS, desligamento após 30 s sem conexão e 3 min sem
  atividade, ligar só com toque longo e carregar desligado sem ligar.
- Bootloader sem anti-rollback: instalar qualquer versão, para frente ou
  para trás.
- Log de diagnóstico por BLE.

## O que ainda não funciona / limitações conhecidas

- **B+ (paddle do pino P0.21) ainda derruba/reinicia o controle** ao ser
  apertado. É o defeito mais antigo do projeto e segue sem causa provada:
  na 0.39 o pino foi desconectado no MCU e o botão passou a ser lido pela
  assinatura saturada do trackpad, sem tempestade de BLE/I2C/flash, e
  mesmo assim o controle cai — o que aponta para causa elétrica/mecânica
  (flex, bateria, curto ao apertar), não resolvida por firmware até aqui.
- **Calibração da bateria ancorada num ponto medido** (carregando,
  raw 552 = 65%; conferido em uso, BAS em 75%): a curva inteira ainda
  pede coleta cheio/perto de acabar para fechar de vez.
- **Modo USB com fio não reproduzido**: as funções do chip USB original
  (controle Xbox 360 por cabo, ADB/toque virtual no Android) não estão
  neste firmware. O chip secundário só é usado para botões virtuais e LED.
- **Trackpad como mouse** (cursor) não implementado; ele é só botões/eixos.
- **Modo PlayStation é identidade + formato de relatório via BLE**, não um
  DualShock 4 de verdade: sem giroscópio, lightbar ou vibração, e os
  gatilhos são digitais (0 ou cheio). O G5 não tem motor de vibração, então
  o rumble do modo Xbox é aceito e ignorado.
- Trackpad ocasionalmente apresenta toque fantasma/oscilação depois de um
  tempo de uso, inclusive em versões consideradas estáveis; componente de
  hardware (flex) não descartado.
- Chiado audível relatado em uso, causa não isolada.
- Home+4 reservado, ainda sem função.
- Sem watchdog no aplicativo e sem botão físico de entrada em DFU: um
  aplicativo válido que trave antes de anunciar só se recupera por SWD.
  Não grave builds experimentais sem o SWD à mão.

## Estrutura do repositório

```
app/          aplicativo (main.c, g5_core, g5_hw, config, Makefile, linker)
bootloader/   bootloader DFU livre (sem anti-rollback) + chave pública
tests/        teste de host da lógica de zonas/botões (test_core.c)
docs/         hardware, pinos, SWD e passo a passo de compilação/instalação
tools/        enviar DFU, compilar, gravar por SWD e probe ESP32/M5Stick
```

## O que você precisa

- Um GameSir G5 que você possa abrir (a primeira instalação é por SWD).
- Um gravador SWD compatível com nRF52 e fios finos para os pads da placa.
  Opções explicadas em [docs/HARDWARE-E-SWD.md](docs/HARDWARE-E-SWD.md):
  M5StickC PLUS2/ESP32 com firmware SWD, J-Link, CMSIS-DAP/DAPLink,
  ST-Link ou Raspberry Pi Pico com Debugprobe.
- **nRF5 SDK 15.3.0** da Nordic (inclui o SoftDevice **S132 6.1.1**).
- **GNU Arm Embedded Toolchain 10.3-2021.10** (`arm-none-eabi-gcc` 10.3.1).
- **micro-ecc v1.0** compilado dentro do SDK (o bootloader usa).
- **nrfutil** para gerar pacotes DFU e o arquivo de settings.
- Um cliente DFU BLE da Nordic (app nRF Connect ou equivalente) para as
  atualizações seguintes.

Nada disso vem neste repositório, de propósito.

## Compilar (resumo)

O passo a passo completo está em
[docs/FERRAMENTAS.md](docs/FERRAMENTAS.md) (mastigado, com as ferramentas
prontas) e [docs/COMPILAR-E-INSTALAR.md](docs/COMPILAR-E-INSTALAR.md)
(referência). Em resumo, os
Makefiles esperam o código dentro da árvore do SDK:

```sh
# aplicativo
cp -R app  <SDK>/examples/ble_peripheral/ble_app_g5
make -C <SDK>/examples/ble_peripheral/ble_app_g5/pca10040/s132/armgcc

# bootloader
cp -R bootloader <SDK>/examples/dfu/bootloader_g5_livre
make -C <SDK>/examples/dfu/bootloader_g5_livre/pca10040_ble/armgcc
```

Antes, configure `GNU_INSTALL_ROOT` no SDK
(`components/toolchain/gcc/Makefile.posix` ou `Makefile.windows`) e compile
o micro-ecc em `external/micro-ecc`.

## Instalar (resumo)

1. **Primeira vez, por SWD** (controle aberto): gravar SoftDevice S132,
   bootloader, aplicativo, settings e UICR. Endereços e ordem em
   [docs/COMPILAR-E-INSTALAR.md](docs/COMPILAR-E-INSTALAR.md) e pads/fios em
   [docs/HARDWARE-E-SWD.md](docs/HARDWARE-E-SWD.md). Atenção: apagar o chip
   apaga o firmware original para sempre. Se quiser tentar backup antes,
   faça isso **antes** do `ERASEALL` pelo método opcional/avançado citado
   no aviso acima e confira o dump; por SWD comum o APPROTECT impede a
   leitura.
2. **Depois, por Bluetooth**: gerar o pacote DFU assinado com o `nrfutil`
   e enviar para `Gamesir-G5-DFU` (ou pelo serviço buttonless com o
   controle conectado em qualquer modo). Sem anti-rollback: qualquer
   versão entra.

### Sobre a chave de assinatura

O bootloader exige pacote DFU **assinado** (ECDSA P-256), mas aceita
qualquer versão. Neste repositório vai **só a chave pública**
(`bootloader/dfu_public_key.c`); a chave privada correspondente **não** é
publicada aqui. Na prática:

- Para assinar os seus próprios pacotes, gere o seu par de chaves com o
  `nrfutil`, substitua `dfu_public_key.c` pela sua chave pública,
  recompile o bootloader e grave-o por SWD na primeira instalação. A
  partir daí você assina com a sua chave privada, que fica só com você.
- Sem trocar a chave pública, você compila o aplicativo, mas não consegue
  gerar pacote DFU aceito por um bootloader gravado com a chave deste
  repositório.

## Hardware em uma olhada

- MCU: nRF52832 (512 KB flash / 64 KB RAM), sem cristal de 32 kHz
  (clock LF é o RC interno calibrado — não mude para XTAL).
- Mapa de flash: SoftDevice `0x00000`, aplicativo `0x26000`, log
  `0x70000`, modo persistido `0x6F000`, bootloader `0x78000`,
  parâmetros do MBR `0x7E000`, settings `0x7F000`.
- Trackpad I2C por bit-bang: SCL P0.20, SDA P0.19, IRQ P0.18.
- Chip USB secundário por UART 115200: RX P0.16, TX P0.17.
- Trava de energia P0.30; carga P0.29 (alto = carregando, confirmado no
  log); bateria AIN7/P0.31 (confirmado no log).

![Placa inteira do GameSir G5 aberta: chip principal, chip USB e pads SWD destacados](docs/images/placa-inteira.webp)

![Placa do GameSir G5 na horizontal com os pads SWD marcados: CLK, DIO, GND e VDD quadrado (não ligar)](docs/images/placa-swd-marcada.png)

```text
Pads SWD (esquerda -> direita, lado do chip):
  o       o       o       []
 CLK     DIO     GND      VDD (quadrado, não ligar)
  1       2       3        4
```

Os três primeiros pads são redondos; o quarto, **VDD**, é quadrado.


![Placa do GameSir G5 ligada ao M5StickC PLUS2 com marcações: CLK, DIO, GND e VDD quadrado (não ligar); G36/G25 para CLK, G26 para DIO e GND para GND](docs/images/m5stick-swd-marcado.webp)

![Gravação por SWD: placa do G5 aberta ligada ao M5StickC PLUS2, alimentado por power bank](docs/images/gravacao-swd-m5stick.webp)

Detalhes, tabela de pinos, diagramas de ligação e o procedimento SWD:
[docs/HARDWARE-E-SWD.md](docs/HARDWARE-E-SWD.md).

## Histórico

O caminho até a 0.47, versão a versão, está em
[docs/HISTORICO.md](docs/HISTORICO.md).

## Contribuir

Issues e pull requests são bem-vindos, principalmente: causa do B+,
calibração completa da bateria, modo mouse do trackpad, função para o
Home+4 e teste dos
modos PS4/Xbox em outros sistemas. Ao relatar defeito, diga a versão
(campo *firmware revision* no Bluetooth), o modo e o que o log mostra.

## Licença e marcas

Código do aplicativo e do bootloader deste projeto: defina a licença ao
publicar (ainda não escolhida). O bootloader é baseado no exemplo
`secure_bootloader` do nRF5 SDK da Nordic, cuja licença é a da Nordic.
GameSir, PlayStation, DualShock e Xbox são marcas dos respectivos donos;
este é um projeto independente, sem afiliação.

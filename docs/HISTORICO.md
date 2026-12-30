# Histórico de versões

Resumo do caminho até a 0.47. As versões `v3`–`v15` são da reconstrução
inicial; de `0.26` em diante, a numeração prematuro atual.

## Reconstrução (v3–v15)

- Firmware original apagado por SWD com autorização do dono (APPROTECT
  ligado, backup impossível) e aplicativo reescrito sobre o nRF5 SDK
  15.3.0 / S132 6.1.1.
- Correções até anunciar e jogar: clock LF em RC interno (sem cristal na
  placa), trava de energia P0.30, SAADC um canal por vez em 10 bits,
  NFCPINS desligado para o direcional, PnP ID e hat 1..8 para o Windows
  criar o HID, log persistente em flash com leitura por BLE.
- Na v15: analógico e direcional perfeitos, botões 1–4 e paddles
  respondendo; select/start/mode/bateria/L4/R4 ainda mortos e LED sem
  acender — porque esses botões não são GPIO, fato só descoberto depois.

## Descoberta do chip USB (0.26–0.30)

- Análise dos firmwares originais mostrou select/start/mode vindos do chip
  USB por UART (RX P0.16, TX P0.17, 115200) e os LEDs comandados pelo
  frame `A6 6A`. A varredura de LED das versões antigas dirigia P0.16/P0.17
  como saída e quebrava esse canal.
- Com o parser dos frames `A7 7A`, select/start/L4/R4 passaram a funcionar;
  depois turbo, mouse, bateria e mode, clique longo e o mapeamento SDL
  exato do original.

## Trackpad e LED (0.31–0.40)

- Setores geométricos e filtros causaram oscilação A↔B e cliques
  fantasmas; o mecanismo estável é o da v15: decisão na primeira amostra,
  trava até soltar, centros calibrados. Resultado atual: quatro regiões
  X/Y/B/A sem zona morta, um botão por região.
- LED do Home: canais de cor bits 4–6 do frame A6 (verde/azul/vermelho);
  azul fixo conectado, piscando desconectado, gradiente de cores ao ligar
  terminando na cor do modo, mesmo se conectar durante a sequência.
- Segurar Home 3 s desliga; 30 s sem conexão desliga sozinho.
- B+ investigado a fundo (pino desconectado, leitura pela assinatura
  saturada do trackpad, sem tempestade de BLE/I2C/flash) e **continua
  derrubando o controle** — causa elétrica/mecânica provável, em aberto.

## Modos e pareamento (0.41–0.42)

- 0.41: Home+1/2/3 por 5 s troca entre padrão (`Gamesir-G5`), PlayStation
  (`Wireless Controller`, 054C:09CC) e Xbox (`Xbox Wireless Controller`,
  045E:0B13), com cor por modo (roxo/azul/verde), modo persistido em
  flash e Home+4 reservado.
- 0.42: endereço BLE e IRK distintos por modo, aplicados pelo Peer
  Manager e conferidos, com bond separado por modo — os três modos
  pareiam no mesmo PC sem excluir um para usar outro.

## Bateria, energia e cores (0.43–0.47)

- 0.43: bateria real — leitura do VBAT AIN7/P0.31 1×/s com filtro de 8
  amostras, BAS atualizado, LEDs de nível e trava de DFU com bateria
  crítica. A primeira leitura veio errada (log antigo relido como bateria).
- 0.44: burst SAADC calibrado e log novo; canal fechado pelo log
  (AIN7 com referência interna, raw 552 carregando = 65%) e desligar após
  **3 minutos sem atividade**.
- 0.45: curva calibrada no ponto medido e BAS real em toda amostra válida
  e ao conectar — conferido em uso em 75%, sem o 100 fixo.
- 0.46: modo padrão **ciano** (verde+azul) no lugar do roxo, gradiente de
  cores fluido ao ligar (duty interpolado com sigma-delta, 4 s) e correção
  da trava ao desligar: se a energia não corta, entra em SYSTEMOFF e
  acorda no Home, sem precisar de reset.
- 0.47: ligar só com **toque longo** no Home (2 s; pique curto não liga) e
  **carregar desligado sem ligar** — plugar o carregador só carrega, sem
  anunciar Bluetooth; toque longo liga plugado. Código atual do
  repositório; a release pronta continua sendo a v0.42.

## Bootloader

Secure Bootloader BLE do SDK com entrada buttonless, anúncio
`Gamesir-G5-DFU`, clock LF em RC, P0.30 alto no início e **sem
anti-rollback** (qualquer versão de aplicativo/bootloader é aceita, para
frente ou para trás), mantendo a exigência de assinatura ECDSA.

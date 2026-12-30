/* Configuracao do hardware do GameSir G5.
 * Fontes: analise offline do firmware 3.17 e mapeamento da ponte do Vinicius
 * (ver ../../resumo-completo-g5-para-outra-ia.md). Pino marcado -1 = ainda
 * nao coletado; nao inventar valor aqui sem evidencia. */
#ifndef G5_CONFIG_H
#define G5_CONFIG_H

/* Trackpad (I2C por software, confirmado no 3.17) */
#define G5_PIN_TOUCH_SCL   20
#define G5_PIN_TOUCH_SDA   19
#define G5_PIN_TOUCH_IRQ   18
#define G5_TOUCH_I2C_ADDR7 0x10   /* byte de escrita 0x20 */

/* Carga/USB e bateria */
#define G5_PIN_POWER_HOLD 30    /* saida alta segura energia (3.17: cfg_out+set P0.30 na inicializacao) */
#define G5_PIN_CHARGE      29     /* nivel alto = carregando (debounce 10/5) */
/* Analogico: AIN2..AIN7 sao botoes(4,5,28), carga(29), trava(30) e
 * VBAT(31); sobram AIN0/P0.02 e AIN1/P0.03 para os eixos.
 * Teste real v5: empurrar p/ esquerda movia o eixo Y p/ cima e p/
 * direita movia Y p/ baixo => o potenciometro fisico X esta no canal
 * que era lido como Y. Canais trocados: X=AIN1/P0.03, Y=AIN0/P0.02.
 * Polaridade de Y ainda a confirmar no teste (cima tem que ir p/ cima). */
#define G5_SAADC_CH_STICK_X 1
#define G5_SAADC_CH_STICK_Y 0
#define G5_SAADC_CH_VBAT   7      /* AIN7/P0.31, VBAT confirmado nos originais */
/* 0.43 bateria: SAADC do VBAT com referencia interna 0,6 V e ganho
 * 1/6 (fundo de escala 3,6 V no pino), aquisicao 40 us p/ divisor
 * de alta impedancia. Raw 10 bits -> tensao no pino = raw*3,6/1023.
 * Calibracao PROVISORIA supondo divisor 1/2 (pino = VBAT/2):
 * 4,20 V -> raw 597 (100%), 3,30 V -> raw 469 (0%). A razao real
 * do divisor nao foi medida; o log tipo 10 grava o bruto filtrado
 * p/ fechar a calibracao com bateria cheia/em uso/perto de acabar.
 * Se o bruto ficar fora de ~430..650, nao confiar na porcentagem
 * ate recalibrar estas constantes. */
#define G5_BATT_RAW_EMPTY  469u   /* 3,30 V com divisor 1/2 (provisorio) */
#define G5_BATT_RAW_FULL   597u   /* 4,20 V com divisor 1/2 (provisorio) */
#define G5_BATT_DFU_MIN_PERCENT 5u /* abaixo disso, sem carga, DFU espera */
/* 0.44: leitura fora desta faixa e implausivel (pino flutuando,
 * divisor chaveado ou canal errado): nao vira porcentagem nem
 * BAS 0%; mantem a ultima valida e o log tipo 8 mostra o bruto
 * de AIN5/AIN6/AIN7 nas duas referencias p/ fechar o canal. */
#define G5_BATT_RAW_PLAUSIBLE_MIN 430u
#define G5_BATT_RAW_PLAUSIBLE_MAX 650u
/* 0.45 CALIBRACAO_045: log da 0.44 (etapa 77) fechou o canal:
 * AIN7 ref interna raw 551..554 (media 552) carregando, estavel,
 * pct 65; AIN7 ref VDD/4 606, AIN5/carga 715, AIN6/trava 892.
 * Canal real e AIN7_INT. Com divisor 1/2, raw 552 = 1,94 V no
 * pino = 3,89 V de bateria carregando, compativel com ~65%.
 * A curva em g5_core.c passa pelo ponto (552, 65) medido.
 * Varredura AIN5/AIN6/AIN7_VDD sai: so AIN7_INT a cada segundo,
 * menos perturbacao do SAADC. BAS atualiza em TODA amostra
 * valida e ao conectar (na 0.44 o BAS leu 100% com pct 65 no
 * log; so atualizar quando a pct mudava nao bastou). */
#define G5_BATT_CAL_RAW_CHARGING 552u
#define G5_BATT_CAL_PCT_CHARGING 65u
#define G5_INACTIVITY_OFF_SCANS 22500u
#define G5_INACTIVITY_STICK_DEADZONE 16

/* Chip USB secundario: controle confirmado; UART ainda nao coletada */
#define G5_PIN_USB_IAP_A   1      /* pulso alto->baixo entra no IAP */
#define G5_PIN_USB_IAP_B   0      /* baixo no IAP, alto fora */
#define G5_PIN_USB_UART_TX (-1)   /* v22: TX nao dirigido, so escuta */
#define G5_PIN_USB_UART_RX 16     /* v22: P0.16, linha do chip USB */
#define G5_USB_UART_BAUD   115200 /* v22 */

/* LEDs: existem e acendem, pinos ainda nao coletados */
#define G5_PIN_LED_0       (-1)   /* PENDENTE: coletar */
#define G5_PIN_LED_1       (-1)   /* PENDENTE: coletar */
#define G5_PIN_LED_2       (-1)   /* PENDENTE: coletar */
#define G5_PIN_LED_3       (-1)   /* PENDENTE: coletar */

/* Direcional fechado pela arvore do 3.17 (0x25E4-0x2650, ativo baixo):
 * 8 sozinho=1, 8+11=2, 11=3, 9+11=4, 9=5, 9+10=6, 10=7, 8+10=8.
 * Com hat classico 1=cima,3=direita,5=baixo,7=esquerda:
 * P0.08=cima, P0.11=direita, P0.09=baixo, P0.10=esquerda. */
#define G5_PIN_HAT_UP      8
#define G5_PIN_HAT_RIGHT   11
#define G5_PIN_HAT_DOWN    9
#define G5_PIN_HAT_LEFT    10

/* Nome BLE e identidade HID coletados no PC */
#define G5_BLE_NAME        "Gamesir-G5"
#define G5_USB_VID         0x05AC
#define G5_USB_PID         0x057A

/* Zonas do trackpad (escala normalizada 0..512).
 * Centros derivados da calibracao da ponte do Vinicius (escala 0..255):
 * A(203,170) B(228,165) X(212,163) Y(208,188) -> x2 para 0..512.
 * Raio padrao maior que o original estimado = melhoria pedida por ele;
 * configuravel em tempo de execucao e salvo em flash (ver g5_zones). */
#define G5_ZONE_RADIUS_DEFAULT 110

#endif

/* Nucleo portavel do G5: sem dependencia de SDK, testavel no PC. */
#ifndef G5_CORE_H
#define G5_CORE_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/* ---- Botoes: pino -> bit interno (varredura do 3.17, ativo em nivel baixo) */
typedef struct { uint8_t pin; uint32_t mask; } g5_button_pin_t;
extern const g5_button_pin_t g5_button_pins[];
extern const size_t g5_button_pin_count;
/* gpio_in: registrador IN do GPIO. Retorna mascara de 32 bits. */
uint32_t g5_scan_buttons(uint32_t gpio_in);
/* Hat 0..8 (0=neutro, 1=cima, 3=direita, 5=baixo, 7=esquerda, pares=diagonal)
 * a partir dos 4 pinos do direcional, na ordem A,B,C,D de g5_config.h. */
uint8_t g5_hat_from_gpio(uint32_t gpio_in);
/* Mascara de pinos do direcional pressionados: bit0=cima bit1=direita
 * bit2=baixo bit3=esquerda (1=pressionado, ativo em nivel baixo). */
uint8_t g5_hat_pressed_mask(uint32_t gpio_in);
/* Filtro do direcional v7: a captura da v6 mostrou os pinos de
 * baixo/esquerda presos em nivel baixo em repouso (hat travado em 6,
 * cima virava esquerda, direita virava baixo, baixo/esquerda nao
 * mudavam). Pino que ja nasce pressionado na primeira amostra e
 * tratado como preso e ignorado ate soltar uma vez; depois volta a
 * valer normalmente. Debounce de 3 amostras iguais (24 ms). */
typedef struct {
    bool started;
    uint8_t stuck;      /* pinos presos em nivel baixo desde o boot */
    uint8_t current;    /* hat aceito */
    uint8_t candidate;
    uint8_t count;
} g5_hat_filter_t;
uint8_t g5_hat_filter_update(g5_hat_filter_t *f, uint32_t gpio_in);

/* ---- Trackpad: parse dos 5 bytes I2C e normalizacao 0..512 */
typedef struct { bool pressed; bool saturated; uint16_t x, y; uint8_t z; uint8_t raw0; bool raw_ok; } g5_touch_t; /* 0.30 saturated=x=y=512 (B+): amostra ignorada por completo, sem relatorio */
void g5_touch_parse(const uint8_t buf[5], g5_touch_t *out);

/* ---- Zonas A/B/X/Y: centro/raio configuraveis, trava ate soltar */
typedef enum { G5_ZONE_NONE=0, G5_ZONE_A=1, G5_ZONE_B=2, G5_ZONE_X=3, G5_ZONE_Y=4 } g5_zone_id_t;
typedef struct { int16_t cx, cy; uint16_t radius; } g5_zone_t;
typedef struct {
    g5_zone_t zone[4];        /* A,B,X,Y */
    g5_zone_id_t latched;     /* trava: deslizar nao troca o botao */
    g5_zone_id_t candidate; uint8_t stable_count; uint8_t release_count;
    int16_t fx, fy; bool filter_started;
} g5_zones_t;
void g5_zones_init_default(g5_zones_t *z);
void g5_zones_set_radius(g5_zones_t *z, uint16_t radius);
/* Retorna a zona ativa; fora de todas = NONE (so coordenada vai no relatorio).
 * Quando varias zonas cobrem o toque, vence o centro mais proximo. */
g5_zone_id_t g5_zones_update(g5_zones_t *z, const g5_touch_t *t);
/* Bit do relatorio HID para a zona (A=bit0,B=bit1,X=bit3,Y=bit4). */
uint32_t g5_zone_button_mask(g5_zone_id_t id);

/* ---- Relatorio HID de controle (formato coletado, 12 bytes) */
#define G5_REPORT_LEN 12
typedef struct {
    uint8_t stick_x, stick_y;     /* centro 128 */
    uint8_t touch_x, touch_y;     /* centro 128; 128,128 = sem toque */
    uint32_t buttons;             /* bits em d[7..10] */
    uint8_t hat;                  /* d[11] & 15; 0=neutro/null, 1..8 direcoes */
    uint8_t diag_pins;            /* d[5] TEMPORARIO v6: bits 0..3 = pinos crus
                                     do direcional (1=pressionado): cima,
                                     direita, baixo, esquerda. Remover depois. */
    uint8_t diag_hat;             /* d[6] TEMPORARIO v6: hat calculado */
} g5_report_state_t;
void g5_report_build(const g5_report_state_t *s, uint8_t out[G5_REPORT_LEN]);
/* SAADC 10 bits -> byte do eixo: centro 512 -> 128, zona morta de
 * +-32 contagens (ruido/torto em repouso) e reescala p/ 0..255. */
uint8_t g5_stick_to_byte(uint16_t raw1023);
/* Filtro do analogico v7 (tremidinha nas extremidades/parado):
 * media movel exponencial (alfa 1/4 por varredura de 8 ms) sobre a
 * leitura crua + histerese de 2 contagens na saida. Movimento grande
 * atravessa em poucas varreduras; ruido de +-poucas contagens some. */
typedef struct { bool started; int32_t ema_x16; uint8_t out; } g5_stick_filter_t;
uint8_t g5_stick_filter_update(g5_stick_filter_t *f, uint16_t raw1023);
/* v22: varredura de LEDs removida; P0.16 = UART RX, 17/25 soltos. */
/* Converte coordenada do trackpad 0..512 para byte do relatorio 0..255. */
uint8_t g5_touch_to_report_byte(uint16_t v512);

/* ---- Log persistente v10 (pedido dele: tudo que pressionar fica
 * salvo no controle p/ enviar depois). Registro de 8 bytes em anel
 * append-only em flash (paginas 0x70000-0x74FFF, abaixo do FDS em
 * 0x75000): word0 = seq monotonico; word1 = tipo[0:4] | pino[4:9] |
 * tick_8ms[9:32]. Tipos: 1 boot, 2 press, 3 release, 4 zona press,
 * 5 zona release, 6 connect, 7 disconnect, 8 clear, 9 carga. */
#define G5_LOG_FLASH_BASE 0x70000u
#define G5_LOG_PAGES 5u
#define G5_LOG_PAGE_SIZE 4096u
#define G5_LOG_RECORD_SIZE 8u
#define G5_LOG_SLOTS (G5_LOG_PAGES * G5_LOG_PAGE_SIZE / G5_LOG_RECORD_SIZE)
typedef struct { uint32_t seq; uint8_t type; uint8_t pin; uint32_t tick8ms; } g5_log_rec_t;
uint32_t g5_log_encode_data(uint8_t type, uint8_t pin, uint32_t tick8ms);
bool g5_log_decode(const uint32_t words[2], g5_log_rec_t *out);
/* Acha o slot do maior seq valido num vetor de slots (2 words/slot);
 * retorna -1 se vazio. Head de escrita = slot seguinte (anel). */
int32_t g5_log_find_head(const uint32_t *slots, uint32_t slot_count, uint32_t *max_seq);

/* ---- Chip USB por UART (v25): frames A7 7A 02 [lo] [hi] [CRC8]
 * vistos no log v24; estado virtual de 16 bits, CRC8 polinomio
 * refletido 0x8C sobre os 2 bytes de payload (confere p/ 10 00,
 * 20 00, 00 01, 00 02). Mapa (analise dos originais): lo bit4 ->
 * select (HID bit10), lo bit5 -> start (bit11), hi bit1 -> mode
 * (bit12/home); L4/R4 candidatos lo/hi bits2/3 e hi bit0 -> bits
 * 24/25 (paddles SDL), a confirmar pelo log de estado tipo 13. */
typedef struct { uint8_t state; uint8_t len; uint8_t payload[2]; uint8_t idx; uint16_t virtual_state; } g5_usb_parser_t;
uint8_t g5_crc8(const uint8_t *data, unsigned len);
bool g5_usb_parser_feed(g5_usb_parser_t *p, uint8_t byte); /* true = frame valido novo */
uint32_t g5_virtual_button_mask(uint16_t virtual_state);

/* ---- Carga: debounce igual ao 3.17 (10 ciclos liga, 5 desliga) */
typedef struct { bool charging; uint8_t high_count, low_count; } g5_charge_t;
bool g5_charge_update(g5_charge_t *c, bool pin_high);

/* ---- Bateria 0.43: filtro e porcentagem (testavel no PC) ----
 * Media central de 8 amostras: ordena, descarta min/max e media
 * as 6 do meio (filtro de 8 do original). Porcentagem por curva
 * LiPo em trechos sobre o raw do AIN7 (constantes em g5_config.h,
 * provisorias ate a coleta de calibracao). LEDs do topo em mascara
 * acumulativa bits0..3; nivel critico pisca o 1o LED. */
uint16_t g5_battery_trimmed_mean(const uint16_t samples[8]);
uint8_t g5_battery_percent_from_raw(uint16_t raw);
uint8_t g5_battery_led_mask(uint8_t percent, bool blink_phase);

#endif

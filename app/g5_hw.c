#include "g5_hw.h"
#include "g5_config.h"

/* Registradores nRF52832 (datasheet Nordic) */
#define REG32(a) (*(volatile uint32_t *)(a))
#define GPIO_OUT     REG32(0x50000504)
#define GPIO_OUTSET  REG32(0x50000508)
#define GPIO_OUTCLR  REG32(0x5000050C)
#define GPIO_IN      REG32(0x50000510)
#define GPIO_DIRSET  REG32(0x50000518)
#define GPIO_DIRCLR  REG32(0x5000051C)
#define GPIO_PIN_CNF(p) REG32(0x50000700 + 4*(p))
/* PIN_CNF: DIR(0) INPUT(1) PULL(2-3: 3=pull-up) DRIVE(8-10) SENSE(16-17) */
#define CNF_INPUT_PULLUP  (0u | (0u<<1) | (3u<<2))
#define CNF_INPUT_NOPULL  (0u | (0u<<1) | (0u<<2))
#define CNF_OUTPUT        (1u | (1u<<1))

static void pin_cfg(int pin, uint32_t cnf) {
    if (pin < 0) return;
    GPIO_PIN_CNF(pin) = cnf;
}

void g5_hw_delay_us(uint32_t us) {
    /* 64 MHz: ~16 ciclos por us em laco simples; suficiente p/ I2C lento. */
    volatile uint32_t n = us * 16;
    while (n--) { __asm volatile ("nop"); }
}

void g5_hw_init(void) {
    /* Trava de energia primeiro: sem isto o regulador cai ao soltar o botao */
    GPIO_OUTSET = (1u << G5_PIN_POWER_HOLD);
    pin_cfg(G5_PIN_POWER_HOLD, 3u | (3u<<2) | (3u<<8)); /* 0.39 B+: trava forte H0H1+pull-up, uma vez */
    /* Botoes e direcional: entrada com pull-up (lista do 3.17) */
    static const uint8_t pullup[] = {4,5,6,7,8,9,10,11,12,13,14,15,22,23,24,26,27,28}; /* 0.39: 21 fora */
    for (unsigned i = 0; i < sizeof(pullup); i++) pin_cfg(pullup[i], CNF_INPUT_PULLUP);
    pin_cfg(G5_PIN_TOUCH_IRQ, CNF_INPUT_PULLUP);
    pin_cfg(G5_PIN_TOUCH_SDA, CNF_INPUT_PULLUP);
    pin_cfg(G5_PIN_TOUCH_SCL, CNF_OUTPUT);
    GPIO_OUTSET = (1u << G5_PIN_TOUCH_SCL);
    pin_cfg(G5_PIN_CHARGE, CNF_INPUT_NOPULL);
    /* v25: inicializacao do chip USB igual ao original 3.17
       (rotina 0x2cdc0): P0.00 saida ALTA, P0.01 saida BAIXA,
       depois delay de 5000 us. Na v22 os dois ficavam entrada
       sem pull e o chip USB nao falava (0 bytes UART no log).
       No power-off o original sobe os dois (P0.00, delay, P0.01)
       antes do frame A6 6A; aqui nao ha power-off, nada muda. */
    GPIO_OUTSET = (1u << 0);
    pin_cfg(0, CNF_OUTPUT);
    GPIO_OUTCLR = (1u << 1);
    pin_cfg(1, CNF_OUTPUT);
    g5_hw_delay_us(5000);
    /* v22: sem varredura de LEDs e sem pull-up em 16/17/25.
       P0.16 vira UART RX (entrada sem pull, init apos o SD);
       17/25 ficam soltos no estado de reset. */
    pin_cfg(16, CNF_INPUT_PULLUP);
    pin_cfg(25, CNF_INPUT_NOPULL); /* 0.37 B+: suspeito nunca dirigido */ /* v25: RX com pull-up, PIN_CNF=12 como o original apos app_uart_init */
    pin_cfg(21, (1u<<1)); /* 0.39 B+: P0.21 desconectado, sem pull, sem sense: botao fora do circuito do MCU; B+ vem da assinatura saturada do trackpad */
    /* LEDs: so configura se o pino ja tiver sido coletado */
    pin_cfg(G5_PIN_LED_0, CNF_OUTPUT); pin_cfg(G5_PIN_LED_1, CNF_OUTPUT);
    pin_cfg(G5_PIN_LED_2, CNF_OUTPUT); pin_cfg(G5_PIN_LED_3, CNF_OUTPUT);
    /* Pinos analogicos do stick: buffer de entrada digital desligado */
    pin_cfg(2, (1u<<1)); pin_cfg(3, (1u<<1));
    /* SAADC: inicializacao minima, canais sob demanda em g5_hw_saadc_read */
    REG32(0x40007000 + 0x500) = 1; /* SAADC ENABLE */
}

uint32_t g5_hw_gpio_in(void) { return GPIO_IN; }

/* v22: P0.30 como o original, PIN_CNF=3 (saida, sem pull, drive
 * padrao); so reafirma o nivel alto a cada varredura de 8 ms. */
void g5_hw_power_hold_reassert(void) {
    GPIO_OUTSET = (1u << G5_PIN_POWER_HOLD); /* 0.39: so OUTSET, sem reescrever PIN_CNF a cada 8 ms */
}
bool g5_hw_charge_pin(void) { return (GPIO_IN >> G5_PIN_CHARGE) & 1u; }

void g5_hw_led_set(int index, bool on) {
    static const int pins[4] = {G5_PIN_LED_0, G5_PIN_LED_1, G5_PIN_LED_2, G5_PIN_LED_3};
    if (index < 0 || index > 3 || pins[index] < 0) return; /* pendente */
    if (on) GPIO_OUTSET = (1u << pins[index]);
    else    GPIO_OUTCLR = (1u << pins[index]);
}

void g5_hw_usb_iap_enter(void) {
    pin_cfg(G5_PIN_USB_IAP_A, CNF_OUTPUT);
    pin_cfg(G5_PIN_USB_IAP_B, CNF_OUTPUT);
    GPIO_OUTSET = (1u << G5_PIN_USB_IAP_A);
    g5_hw_delay_us(1000);
    GPIO_OUTCLR = (1u << G5_PIN_USB_IAP_A) | (1u << G5_PIN_USB_IAP_B);
}
void g5_hw_usb_iap_exit(void) { GPIO_OUTSET = (1u << G5_PIN_USB_IAP_B); }

/* ---- I2C por software (open-drain simulado com direcao do pino) ---- */
static void sda_release(void) { pin_cfg(G5_PIN_TOUCH_SDA, CNF_INPUT_PULLUP); }
static void sda_low(void) { GPIO_OUTCLR = (1u<<G5_PIN_TOUCH_SDA); pin_cfg(G5_PIN_TOUCH_SDA, CNF_OUTPUT); }
static void scl_high(void) { GPIO_OUTSET = (1u<<G5_PIN_TOUCH_SCL); g5_hw_delay_us(5); }
static void scl_low(void)  { GPIO_OUTCLR = (1u<<G5_PIN_TOUCH_SCL); g5_hw_delay_us(5); }
static bool sda_read(void) { return (GPIO_IN >> G5_PIN_TOUCH_SDA) & 1u; }

static bool i2c_write_byte(uint8_t b) {
    for (int i = 7; i >= 0; i--) {
        scl_low();
        if (b & (1u<<i)) sda_release(); else sda_low();
        scl_high();
    }
    scl_low(); sda_release(); scl_high();
    bool ack = !sda_read();
    scl_low();
    return ack;
}
static uint8_t i2c_read_byte(bool ack) {
    uint8_t b = 0;
    sda_release();
    for (int i = 7; i >= 0; i--) {
        scl_high();
        if (sda_read()) b |= (1u<<i);
        scl_low();
    }
    if (ack) sda_low(); else sda_release();
    scl_high(); scl_low(); sda_release();
    return b;
}
static void i2c_start(void) { sda_release(); scl_high(); sda_low(); g5_hw_delay_us(5); scl_low(); }
static void i2c_stop(void)  { scl_low(); sda_low(); scl_high(); sda_release(); g5_hw_delay_us(5); }

bool g5_hw_touch_read(g5_touch_t *out) {
    uint8_t buf[5];
    for (int attempt = 0; attempt < 3; attempt++) { /* 0.39 B+: 3 tentativas, sem tempestade I2C no handler */
        i2c_start();
        if (!i2c_write_byte((G5_TOUCH_I2C_ADDR7 << 1) | 0)) { i2c_stop(); continue; }
        if (!i2c_write_byte(0x00)) { i2c_stop(); continue; } /* registrador 0 */
        i2c_start();
        if (!i2c_write_byte((G5_TOUCH_I2C_ADDR7 << 1) | 1)) { i2c_stop(); continue; }
        for (int i = 0; i < 5; i++) buf[i] = i2c_read_byte(i < 4);
        i2c_stop();
        g5_touch_parse(buf, out);
        return true;
    }
    out->pressed = false; out->saturated = false; out->x = out->y = 256; out->z = 0; out->raw0 = 0; out->raw_ok = false; /* v26/0.37 */
    return false;
}

/* SAADC leitura unica (canal 0..7). Configuracao simples; calibracao e
 * limiares de bateria vem da coleta pendente. */
uint16_t g5_hw_saadc_read(uint8_t channel) {
    if (channel > 7) return 0;
    /* Um canal por vez: com varios canais habilitados o SAADC amostra
     * todos em ordem e, com MAXCNT=1, so o primeiro resultado entra no
     * buffer (era o bug do analogico: Y lia o mesmo canal do X). */
    for (int i = 0; i < 8; i++) {
        volatile uint32_t *c = (volatile uint32_t *)(0x40007000 + 0x510 + i*0x10);
        c[0] = (i == channel) ? (uint32_t)(channel + 1) : 0; /* PSELP */
        c[1] = 0;                                            /* PSELN=NC */
        /* CONFIG: GAIN bits 8-10 =1/4 (2), REFSEL bit 12 =VDD/4
         * (fundo de escala = VDD), TACQ bits 16-18 =10us (2),
         * MODE bit 20 =0 (single-ended). */
        c[2] = (2u<<8) | (1u<<12) | (2u<<16);
        c[3] = 0;
    }
    REG32(0x40007000 + 0x500) = 1;   /* 0.39: SAADC liga so p/ ler */
    REG32(0x40007000 + 0x5F0) = 1;   /* RESOLUTION = 10 bits */
    static int16_t result;
    result = 0;
    REG32(0x40007000 + 0x62C) = (uint32_t)&result; /* RESULT.PTR */
    REG32(0x40007000 + 0x630) = 1;                 /* RESULT.MAXCNT */
    /* Offsets SAADC (nrf52.h): TASKS_START 0x000, SAMPLE 0x004,
     * STOP 0x008; EVENTS_STARTED 0x100, END 0x104, STOPPED 0x114.
     * Antes estavam deslocados: START nunca era emitido e o resultado
     * ficava sempre 0 (analogico 00 00 no relatorio). */
    REG32(0x40007000 + 0x100) = 0;                 /* EVENTS_STARTED */
    REG32(0x40007000 + 0x104) = 0;                 /* EVENTS_END */
    REG32(0x40007000 + 0x114) = 0;                 /* EVENTS_STOPPED */
    REG32(0x40007000 + 0x000) = 1;                 /* TASKS_START */
    uint32_t guard = 100000;
    while (!REG32(0x40007000 + 0x100) && guard--) { }
    REG32(0x40007000 + 0x004) = 1;                 /* TASKS_SAMPLE */
    guard = 100000;
    while (!REG32(0x40007000 + 0x104) && guard--) { }
    REG32(0x40007000 + 0x008) = 1;                 /* TASKS_STOP */
    guard = 100000;
    while (!REG32(0x40007000 + 0x114) && guard--) { } /* EVENTS_STOPPED */
    REG32(0x40007000 + 0x114) = 0;
    REG32(0x40007000 + 0x500) = 0;   /* 0.39: SAADC desliga apos ler, sem consumo parado */
    if (result < 0) return 0;
    return result > 1023 ? 1023 : (uint16_t)result;
}

/* v22: UART0 so escuta no P0.16 (linha do chip USB), 115200 8N1.
 * TX/RTS/CTS desconectados (0xFFFFFFFF): nada e dirigido para fora.
 * IRQ RXDRDY (prioridade 6, livre com o SoftDevice) enche anel de
 * 256 bytes; a varredura de 8 ms drena para o log persistente.
 * Registradores UART0 (0x40002000): STARTRX 0x000, RXDRDY 0x108,
 * ERROR 0x124, ERRORSRC 0x480, ENABLE 0x500 (=4), PSELRTS 0x508,
 * PSELTXD 0x50C, PSELCTS 0x510, PSELRXD 0x514, RXD 0x518,
 * BAUDRATE 0x524 (115200 = 0x01D7E000), CONFIG 0x56C, INTENSET 0x304. */
#define UART0_BASE 0x40002000u
static volatile uint8_t  m_uart_ring[256];
static volatile uint8_t  m_uart_head, m_uart_tail; /* head=leitura */
/* v25: baud fixo em 115200 (o que funcionou no log v24: frames
 * A7 7A legiveis); varredura de baud removida. */
void UARTE0_UART0_IRQHandler(void) {
    if (REG32(UART0_BASE + 0x108)) {          /* EVENTS_RXDRDY */
        REG32(UART0_BASE + 0x108) = 0;
        uint8_t b = (uint8_t)REG32(UART0_BASE + 0x518); /* RXD */
        uint8_t next = (uint8_t)(m_uart_tail + 1u);
        if (next != m_uart_head) { m_uart_ring[m_uart_tail] = b; m_uart_tail = next; }
    }
    if (REG32(UART0_BASE + 0x124)) {          /* EVENTS_ERROR */
        REG32(UART0_BASE + 0x124) = 0;
        REG32(UART0_BASE + 0x480) = 0xFu;     /* limpa ERRORSRC */
    }
}
void g5_hw_uart_rx_init(void) {
    pin_cfg(16, CNF_INPUT_PULLUP); /* v25: pull-up no RX como o original */
    REG32(UART0_BASE + 0x500) = 0;            /* ENABLE off p/ configurar */
    REG32(UART0_BASE + 0x508) = 0xFFFFFFFFu;  /* PSELRTS desconectado */
    REG32(UART0_BASE + 0x50C) = 17u;          /* v25: PSELTXD=P0.17, TX ligado em idle alto como no app_uart_init original; nenhum byte e enviado */
    REG32(UART0_BASE + 0x510) = 0xFFFFFFFFu;  /* PSELCTS desconectado */
    REG32(UART0_BASE + 0x514) = 16u;          /* PSELRXD = P0.16 */
    REG32(UART0_BASE + 0x524) = 0x01D7E000u;  /* BAUDRATE 115200 */
    REG32(UART0_BASE + 0x56C) = 0u;           /* CONFIG 8N1, sem flow */
    REG32(UART0_BASE + 0x108) = 0;
    REG32(UART0_BASE + 0x124) = 0;
    REG32(UART0_BASE + 0x480) = 0xFu;
    REG32(UART0_BASE + 0x304) = (1u<<2) | (1u<<9); /* INTENSET RXDRDY+ERROR */
    *(volatile uint8_t *)(0xE000E400u + 2u) = (6u<<5); /* NVIC prio 6, IRQ2 */
    REG32(0xE000E100u) = (1u<<2);             /* NVIC ISER IRQ2 */
    REG32(UART0_BASE + 0x500) = 4u;           /* ENABLE UART */
    REG32(UART0_BASE + 0x000) = 1u;           /* TASKS_STARTRX */
    REG32(UART0_BASE + 0x008) = 1u;           /* v25: TASKS_STARTTX, so idle alto, sem enviar byte */
}
unsigned g5_hw_uart_rx_read(uint8_t *buf, unsigned max) {
    unsigned n = 0;
    while (n < max && m_uart_head != m_uart_tail) {
        buf[n++] = m_uart_ring[m_uart_head];
        m_uart_head = (uint8_t)(m_uart_head + 1u);
    }
    return n;
}

/* v25: frame periodico do original (3.10 0x26762, 3.30 0x275e0):
 * A6 6A 02 [LED] [estado] [CRC8], a cada 100 ticks (~100 ms),
 * exceto modo 5. LED=0 e estado=0x10 (BLE) aqui; CRC8 polinomio
 * refletido 0x8C so sobre o payload: crc(00,10)=0x9D. Sem este
 * frame o chip USB nao fala (v22: 0 bytes RX). TX por polling de
 * TXDRDY com teto, 6 bytes a 115200 = ~0,5 ms. */
void g5_hw_usb_a6_periodic(void) { g5_hw_usb_a6_periodic_led(0u); }
void g5_hw_usb_a6_periodic_led(uint8_t led) {
    uint8_t payload[2] = {led, 0x10u}; uint8_t crc = 0;
    for (unsigned i = 0; i < 2u; i++) { crc ^= payload[i];
        for (int b = 0; b < 8; b++) crc = (crc & 1u) ? (uint8_t)((crc >> 1) ^ 0x8Cu) : (uint8_t)(crc >> 1); }
    uint8_t frame[6] = {0xA6u, 0x6Au, 0x02u, led, 0x10u, crc};
    for (unsigned i = 0; i < sizeof(frame); i++) {
        REG32(UART0_BASE + 0x11C) = 0; REG32(UART0_BASE + 0x51C) = frame[i];
        uint32_t guard = 200000; while (!REG32(UART0_BASE + 0x11C) && guard--) { } }
}

/* 0.37: segurar Home desliga, sequencia do original: frame A6
   LED=0 3x, P0.00 alto, delay, P0.01 alto, P0.30 clear+entrada. */
void g5_hw_power_off(void) {
    for (int i=0;i<3;i++) { g5_hw_usb_a6_periodic_led(0u); g5_hw_delay_us(10000); }
    GPIO_OUTSET=(1u<<0); pin_cfg(0,CNF_OUTPUT); g5_hw_delay_us(5000);
    GPIO_OUTSET=(1u<<1); pin_cfg(1,CNF_OUTPUT); g5_hw_delay_us(5000);
    GPIO_OUTCLR=(1u<<G5_PIN_POWER_HOLD); pin_cfg(G5_PIN_POWER_HOLD,CNF_INPUT_NOPULL);
    for (;;) { __asm volatile("wfi"); }
}

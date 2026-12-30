#include "g5_core.h"
#include "g5_config.h"

/* Mapa extraido da rotina de varredura do 3.17 (0x254C).
 * Bits 0,1,3,4 (A,B,X,Y) e 16..23 vem do estado interno/trackpad no
 * original; aqui os de zona sao gerados por g5_zones_update e os demais
 * (letras 20..23, A+/X+/Y+/B+ 16..19) sao derivados no relatorio. */
const g5_button_pin_t g5_button_pins[] = {
    { 6,  0x00000040u }, { 7,  0x00000080u },
    { 4,  0x00000100u }, { 5,  0x00000200u },
    { 28, 0x00001000u },
    /* SDL Windows: paddle2:b24 paddle1:b25 paddle4:b26 paddle3:b27
       (L4/R4 fisicos sao paddles; pinos 24/23/22/21 ja respondiam) */
    { 26, 0x00002000u }, { 27, 0x10000000u }, /* 0.28: R5 bit28, sem colidir misc5 b23 */ /* v15: L3 so bit13/joy14, sem duplicar bit22/joy23 */
    { 24, 0x01000000u }, { 23, 0x02000000u },
    { 22, 0x04000000u }, /* 0.39: pin21/B+ fora da tabela, vem do saturado */
    /* v9: captura v8 D5=0x4F D6=0xFF = pinos 12/13/14/15 JA foram a
       nivel baixo desde o boot (alem da base 0x060F), ou seja esses
       botoes chegam ao chip; so caiam nos bits altos 28-31, que no
       joy.cpl sao botoes 29-32 e nao start/select/L4/R4. Duplicar nos
       bits da ponte dele (10=select, 11=start; 14/15 livres p/ L4/R4)
       mantendo os bits originais. Ordem 12=select/13=start e
       14=L4/15=R4 a confirmar no teste; se trocar, inverte na v10. */
    { 12, 0x00100000u }, { 13, 0x00200000u }, /* 0.28 SDL misc2:b20 misc3:b21 */
    /* P0.14/P0.15: variante do 3.17; teste real v6 mostrou L4/R4 sem
     * responder e sao os unicos pinos de botao nao lidos (bits 30/31).
     * Habilitados na v7 com pull-up. */
    { 14, 0x00400000u }, { 15, 0x00800000u }, /* 0.28 SDL misc4:b22 misc5:b23 */
    /* v22: 16/17/25 fora da tabela: P0.16 e UART RX do chip USB,
       17/25 soltos sem pull-up nem varredura de LED. */
};
const size_t g5_button_pin_count = sizeof(g5_button_pins)/sizeof(g5_button_pins[0]);

uint32_t g5_scan_buttons(uint32_t gpio_in) {
    uint32_t mask = 0;
    for (size_t i = 0; i < g5_button_pin_count; i++)
        if (!(gpio_in & (1u << g5_button_pins[i].pin)))
            mask |= g5_button_pins[i].mask;
    return mask;
}

uint8_t g5_hat_from_gpio(uint32_t gpio_in) {
    /* Pinos fechados pela arvore do 3.17: cima 8, direita 11,
     * baixo 9, esquerda 10 (antes direita/baixo estavam trocados). */
    bool up    = !(gpio_in & (1u << G5_PIN_HAT_UP));
    bool right = !(gpio_in & (1u << G5_PIN_HAT_RIGHT));
    bool down  = !(gpio_in & (1u << G5_PIN_HAT_DOWN));
    bool left  = !(gpio_in & (1u << G5_PIN_HAT_LEFT));
    int x = (right ? 1 : 0) - (left ? 1 : 0);
    int y = (down ? 1 : 0) - (up ? 1 : 0);
    static const uint8_t table[3][3] = { /* [y+1][x+1] */
        {8,1,2}, {7,0,3}, {6,5,4}
    };
    return table[y+1][x+1];
}

static uint16_t clamp512(int32_t v) {
    if (v < 0) return 0;
    if (v > 512) return 512;
    return (uint16_t)v;
}

void g5_touch_parse(const uint8_t buf[5], g5_touch_t *out) {
    /* Parse confirmado no 3.17: X/Y de 12 bits empacotados, clamp
     * 12..500 e escala para 0..512; buf[4] = pressao Z. */
    uint16_t x = (uint16_t)(buf[2] | (buf[1] << 4));
    uint16_t y = (uint16_t)((buf[3] << 4) | (buf[2] >> 4));
    out->z = buf[4]; out->raw0 = buf[0]; out->raw_ok = true; /* v26 diagnostico */
    /* 0.27: repouso z 0-8 x/y 0 raw0=0; toque real z=158 raw0=0x23.
       So toque real com z alto e bit0, senao setor nasce preso. */
    out->pressed = (buf[0] & 0x01) && out->z >= 16u; /* 0.38: toque real, repouso z0-8/raw0=0 nao gera fantasma */
    /* 0.30: B+ ainda crashava com x=y=512 na 0.29, que so desmarcava
       pressed mas ainda gerava relatorio/log nesse estado. Amostra
       saturada (raw x>=500 e y>=500, escala 512/512) e marcada e
       ignorada por completo: sem setor, sem coordenada, sem
       relatorio HID enquanto durar. Causa eletrica nao provada. */
    out->saturated = (x >= 500u && y >= 500u);
    if (out->saturated) {
        out->pressed = false; out->x = 0; out->y = 0;
        return;
    }
    if (x < 12) x = 12;
    if (x > 500) x = 500;
    if (y < 12) y = 12;
    if (y > 500) y = 500;
    out->x = clamp512(((int32_t)x - 12) * 512 / (500 - 12));
    out->y = clamp512(((int32_t)y - 12) * 512 / (500 - 12));
}

void g5_zones_init_default(g5_zones_t *z) {
    /* 0.33: centros/raio exatamente da v15 exata, sem areas novas. */
    z->zone[0] = (g5_zone_t){406, 340, G5_ZONE_RADIUS_DEFAULT}; /* A */
    z->zone[1] = (g5_zone_t){456, 330, G5_ZONE_RADIUS_DEFAULT}; /* B */
    z->zone[2] = (g5_zone_t){424, 326, G5_ZONE_RADIUS_DEFAULT}; /* X */
    z->zone[3] = (g5_zone_t){416, 376, G5_ZONE_RADIUS_DEFAULT}; /* Y */
    z->latched = G5_ZONE_NONE;
}

void g5_zones_set_radius(g5_zones_t *z, uint16_t radius) {
    for (int i = 0; i < 4; i++) z->zone[i].radius = radius;
}

g5_zone_id_t g5_zones_update(g5_zones_t *z, const g5_touch_t *t) {
    /* 0.38: quatro divisoes SEM dead zone e sem oscilacao.
       Divisao = centro calibrado mais perto (Voronoi dos centros
       reais da v15 A406,340 B456,330 X424,326 Y416,376), SEM
       raio: todo toque real cai em exatamente uma divisao, X=X,
       Y=Y, B=B, A=A. Decisao na primeira amostra e trava ate
       soltar (mecanismo estavel da v15): sem EMA, sem candidato,
       sem setor diagonal. Soltar zera na hora. */
    if (t->saturated) { z->latched = G5_ZONE_NONE; return G5_ZONE_NONE; }
    if (!t->pressed) { z->latched = G5_ZONE_NONE; return G5_ZONE_NONE; }
    if (z->latched != G5_ZONE_NONE) return z->latched;
    int32_t best = -1; g5_zone_id_t best_id = G5_ZONE_NONE;
    for (int i = 0; i < 4; i++) {
        int32_t dx = (int32_t)t->x - z->zone[i].cx;
        int32_t dy = (int32_t)t->y - z->zone[i].cy;
        int32_t d2 = dx*dx + dy*dy;
        if (best < 0 || d2 < best) { best = d2; best_id = (g5_zone_id_t)(i+1); }
    }
    z->latched = best_id;
    return best_id;
}

uint32_t g5_zone_button_mask(g5_zone_id_t id) {
    switch (id) {
        /* SDL oficial do G5 (Windows): a:b16 b:b19 x:b17 y:b18 e
           misc2..5:b20..23 (zonas do trackpad); Linux: a:b0 b:b1
           x:b3 y:b4. Gerar os dois conjuntos fecha os dois. */
        case G5_ZONE_A: return (1u<<16); /* 0.38 SDL a:b16, um botao so */
        case G5_ZONE_B: return (1u<<19); /* 0.38 SDL b:b19 */
        case G5_ZONE_X: return (1u<<17); /* 0.38 SDL x:b17 */
        case G5_ZONE_Y: return (1u<<18); /* 0.38 SDL y:b18 */
        default: return 0;
    }
}

uint8_t g5_touch_to_report_byte(uint16_t v512) {
    uint32_t v = ((uint32_t)v512 * 255u) / 512u;
    return (uint8_t)(v > 255 ? 255 : v);
}

void g5_report_build(const g5_report_state_t *s, uint8_t out[G5_REPORT_LEN]) {
    out[0] = 2;                 /* report ID coletado */
    out[1] = s->stick_x;
    out[2] = s->stick_y;
    out[3] = s->touch_x;
    out[4] = s->touch_y;
    out[5] = s->diag_pins;      /* TEMPORARIO v6 (pad no report map) */
    out[6] = s->diag_hat;       /* TEMPORARIO v6 */
    out[7]  = (uint8_t)(s->buttons & 0xFF);
    out[8]  = (uint8_t)((s->buttons >> 8) & 0xFF);
    out[9]  = (uint8_t)((s->buttons >> 16) & 0xFF);
    out[10] = (uint8_t)((s->buttons >> 24) & 0xFF);
    out[11] = (uint8_t)(s->hat & 0x0F);
}

uint8_t g5_stick_to_byte(uint16_t raw1023) {
    int32_t v = raw1023 > 1023 ? 1023 : raw1023;
    int32_t d = v - 512;
    if (d >= -32 && d <= 32) return 128;
    if (d > 32)  return (uint8_t)(128 + (d - 32) * 127 / (511 - 32));
    return (uint8_t)(128 - (-d - 32) * 128 / (512 - 32));
}

uint8_t g5_crc8(const uint8_t *data, unsigned len) {
    uint8_t crc = 0;
    for (unsigned i = 0; i < len; i++) {
        crc ^= data[i];
        for (int b = 0; b < 8; b++)
            crc = (crc & 1u) ? (uint8_t)((crc >> 1) ^ 0x8Cu) : (uint8_t)(crc >> 1);
    }
    return crc;
}
bool g5_usb_parser_feed(g5_usb_parser_t *p, uint8_t byte) {
    switch (p->state) {
        case 0: p->state = (byte == 0xA7u) ? 1u : 0u; return false;
        case 1: p->state = (byte == 0x7Au) ? 2u : (byte == 0xA7u ? 1u : 0u); return false;
        case 2:
            if (byte != 2u) { p->state = (byte == 0xA7u) ? 1u : 0u; return false; }
            p->len = byte; p->idx = 0; p->state = 3u; return false;
        case 3:
            p->payload[p->idx++] = byte;
            if (p->idx >= p->len) p->state = 4u;
            return false;
        default:
            p->state = 0u;
            if (byte != g5_crc8(p->payload, 2u)) return false;
            p->virtual_state = (uint16_t)(p->payload[0] | ((uint16_t)p->payload[1] << 8));
            return true;
    }
}
uint32_t g5_virtual_button_mask(uint16_t v) {
    uint32_t m = 0;
    if (v & 0x0010u) m |= (1u << 10); /* select */
    if (v & 0x0020u) m |= (1u << 11); /* start */
    if (v & 0x0200u) m |= (1u << 12); /* mode -> home */
    if (v & 0x0004u) m |= (1u << 24); /* SDL paddle2:b24 (L4) */
    if (v & 0x0008u) m |= (1u << 25); /* SDL paddle1:b25 (R4) */
    /* 0.28: cada bit virtual restante num bit distinto, sem colidir
       bateria/turbo em 15 nem mode/mouse em 16 (teste 0.27). O numero
       que acender identifica o botao; log tipo13 confirma o estado. */
    if (v & 0x0100u) m |= (1u << 26); /* SDL paddle4:b26 */
    if (v & 0x0400u) m |= (1u << 27); /* SDL paddle3:b27 */
    if (v & 0x0800u) m |= (1u << 29);
    if (v & 0x0001u) m |= (1u << 14);
    if (v & 0x0002u) m |= (1u << 15);
    if (v & 0x0040u) m |= (1u << 4);
    if (v & 0x0080u) m |= (1u << 5);
    if (v & 0x1000u) m |= (1u << 30);
    if (v & 0x2000u) m |= (1u << 31);
    return m;
}

uint16_t g5_battery_trimmed_mean(const uint16_t samples[8]) {
    uint16_t s[8];
    for (int i = 0; i < 8; i++) s[i] = samples[i];
    for (int i = 1; i < 8; i++) { /* insertion sort, 8 elementos */
        uint16_t v = s[i]; int j = i - 1;
        while (j >= 0 && s[j] > v) { s[j + 1] = s[j]; j--; }
        s[j + 1] = v;
    }
    uint32_t sum = 0;
    for (int i = 1; i < 7; i++) sum += s[i]; /* descarta min/max */
    return (uint16_t)((sum + 3u) / 6u);
}
uint8_t g5_battery_percent_from_raw(uint16_t raw) {
    /* Trechos (raw, %): curva LiPo tipica mapeada pelo divisor
       provisorio de g5_config.h; interpolar linear entre pontos. */
    /* 0.45 CALIBRACAO_045: ponto (552, 65) medido no log da
       0.44 carregando; demais pontos da curva LiPo/divisor 1/2. */
    static const uint16_t pts_raw[8] = {
        G5_BATT_RAW_EMPTY, 512u, 526u, 540u,
        G5_BATT_CAL_RAW_CHARGING, 575u, 590u, G5_BATT_RAW_FULL };
    static const uint8_t pts_pct[8] = {
        0u, 10u, 25u, 50u, G5_BATT_CAL_PCT_CHARGING, 85u, 95u, 100u };
    if (raw <= pts_raw[0]) return 0u;
    if (raw >= pts_raw[7]) return 100u;
    for (int i = 1; i < 8; i++) {
        if (raw <= pts_raw[i]) {
            uint32_t span = (uint32_t)(pts_raw[i] - pts_raw[i - 1]);
            uint32_t off = (uint32_t)(raw - pts_raw[i - 1]);
            uint32_t pct = pts_pct[i - 1] +
                (off * (uint32_t)(pts_pct[i] - pts_pct[i - 1]) + span / 2u) / span;
            return (uint8_t)(pct > 100u ? 100u : pct);
        }
    }
    return 100u;
}
uint8_t g5_battery_led_mask(uint8_t percent, bool blink_phase) {
    if (percent >= 75u) return 0x0Fu;
    if (percent >= 50u) return 0x07u;
    if (percent >= 25u) return 0x03u;
    if (percent > G5_BATT_DFU_MIN_PERCENT) return 0x01u;
    return blink_phase ? 0x01u : 0x00u; /* critico: 1o LED piscando */
}
bool g5_charge_update(g5_charge_t *c, bool pin_high) {
    if (pin_high) {
        c->low_count = 0;
        if (c->high_count < 10) c->high_count++;
        if (c->high_count >= 10) c->charging = true;
    } else {
        c->high_count = 0;
        if (c->low_count < 5) c->low_count++;
        if (c->low_count >= 5) c->charging = false;
    }
    return c->charging;
}

uint8_t g5_hat_pressed_mask(uint32_t gpio_in) {
    uint8_t m = 0;
    if (!(gpio_in & (1u << G5_PIN_HAT_UP)))    m |= 1u;
    if (!(gpio_in & (1u << G5_PIN_HAT_RIGHT))) m |= 2u;
    if (!(gpio_in & (1u << G5_PIN_HAT_DOWN)))  m |= 4u;
    if (!(gpio_in & (1u << G5_PIN_HAT_LEFT)))  m |= 8u;
    return m;
}

static uint8_t hat_from_mask(uint8_t m) {
    int x = ((m & 2u) ? 1 : 0) - ((m & 8u) ? 1 : 0);
    int y = ((m & 4u) ? 1 : 0) - ((m & 1u) ? 1 : 0);
    static const uint8_t table[3][3] = { {8,1,2}, {7,0,3}, {6,5,4} };
    return table[y+1][x+1];
}

uint8_t g5_hat_filter_update(g5_hat_filter_t *f, uint32_t gpio_in) {
    uint8_t pressed = g5_hat_pressed_mask(gpio_in);
    if (!f->started) { /* calibracao: o que nasce pressionado esta preso */
        f->started = true;
        f->stuck = pressed;
        f->current = 0; f->candidate = 0; f->count = 0;
    }
    f->stuck &= pressed; /* soltou uma vez: deixa de ser preso */
    uint8_t h = hat_from_mask((uint8_t)(pressed & ~f->stuck));
    if (h == f->current) { f->candidate = h; f->count = 0; }
    else if (h == f->candidate) {
        if (++f->count >= 3) { f->current = h; f->count = 0; }
    } else { f->candidate = h; f->count = 1; }
    return f->current;
}

uint8_t g5_stick_filter_update(g5_stick_filter_t *f, uint16_t raw1023) {
    int32_t target = (int32_t)(raw1023 > 1023 ? 1023 : raw1023) << 4;
    if (!f->started) {
        f->started = true; f->ema_x16 = target;
        f->out = g5_stick_to_byte(raw1023);
        return f->out;
    }
    f->ema_x16 += (target - f->ema_x16) / 4;
    uint8_t v = g5_stick_to_byte((uint16_t)(f->ema_x16 >> 4));
    int d = (int)v - (int)f->out;
    if (d >= 2 || d <= -2 || v == 0 || v == 255 || v == 128) f->out = v;
    return f->out;
}

uint32_t g5_log_encode_data(uint8_t type, uint8_t pin, uint32_t tick8ms) {
    return (uint32_t)(type & 0xFu) | ((uint32_t)(pin & 0x1Fu) << 4) |
           ((tick8ms & 0x7FFFFFu) << 9);
}
bool g5_log_decode(const uint32_t words[2], g5_log_rec_t *out) {
    if (words[0] == 0u || words[0] == 0xFFFFFFFFu) return false;
    if (words[1] == 0xFFFFFFFFu) return false;
    out->seq = words[0];
    out->type = (uint8_t)(words[1] & 0xFu);
    out->pin = (uint8_t)((words[1] >> 4) & 0x1Fu);
    out->tick8ms = words[1] >> 9;
    return out->type >= 1u && out->type <= 15u; /* v26 tipo14=toque x/y/pressed, tipo15=z/raw0 */
}
int32_t g5_log_find_head(const uint32_t *slots, uint32_t slot_count, uint32_t *max_seq) {
    int32_t best = -1; uint32_t best_seq = 0;
    for (uint32_t i = 0; i < slot_count; i++) {
        g5_log_rec_t r;
        if (g5_log_decode(&slots[i*2], &r) && r.seq > best_seq) {
            best_seq = r.seq; best = (int32_t)i;
        }
    }
    if (max_seq) *max_seq = best_seq;
    return best;
}

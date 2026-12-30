#include "g5_core.h"
#include <stdio.h>
#include <string.h>
#include <assert.h>
int main(void) {
    /* Repouso coletado: 02 80 80 80 80 00 00 00 00 00 00 00 */
    g5_report_state_t s = {128,128,128,128,0,0};
    uint8_t r[G5_REPORT_LEN]; g5_report_build(&s, r);
    const uint8_t idle[G5_REPORT_LEN] = {2,128,128,128,128,0,0,0,0,0,0,0};
    assert(memcmp(r, idle, G5_REPORT_LEN) == 0);

    /* Botao P0.06 ativo em nivel baixo -> bit 6 */
    uint32_t gpio = 0xFFFFFFFFu & ~(1u<<6);
    assert(g5_scan_buttons(gpio) == 0x40u);
    assert(g5_scan_buttons(0xFFFFFFFFu) == 0);

    /* Hat fechado pela arvore do 3.17: 8=cima,11=direita,9=baixo,10=esq */
    assert(g5_hat_from_gpio(0xFFFFFFFFu) == 0);
    assert(g5_hat_from_gpio(0xFFFFFFFFu & ~(1u<<8)) == 1);
    assert(g5_hat_from_gpio(0xFFFFFFFFu & ~((1u<<8)|(1u<<11))) == 2);
    assert(g5_hat_from_gpio(0xFFFFFFFFu & ~(1u<<11)) == 3);
    assert(g5_hat_from_gpio(0xFFFFFFFFu & ~((1u<<9)|(1u<<11))) == 4);
    assert(g5_hat_from_gpio(0xFFFFFFFFu & ~(1u<<9)) == 5);
    assert(g5_hat_from_gpio(0xFFFFFFFFu & ~((1u<<9)|(1u<<10))) == 6);
    assert(g5_hat_from_gpio(0xFFFFFFFFu & ~(1u<<10)) == 7);
    assert(g5_hat_from_gpio(0xFFFFFFFFu & ~((1u<<8)|(1u<<10))) == 8);

    /* Zonas: toque no centro do A gera A; deslizar nao troca; soltar limpa */
    g5_zones_t z; g5_zones_init_default(&z);
    g5_touch_t t = {true, 406, 340, 50};
    assert(g5_zones_update(&z, &t) == G5_ZONE_A);
    t.x = 456; t.y = 330; /* centro do B, mas travado no A */
    assert(g5_zones_update(&z, &t) == G5_ZONE_A);
    t.pressed = false;
    assert(g5_zones_update(&z, &t) == G5_ZONE_NONE);
    t.pressed = true; t.x = 456; t.y = 330;
    assert(g5_zones_update(&z, &t) == G5_ZONE_B);
    assert(g5_zone_button_mask(G5_ZONE_B) == ((1u<<19)|(1u<<21)));
    assert(g5_zone_button_mask(G5_ZONE_A) == ((1u<<16)|(1u<<20)));
    /* Fora de tudo: nenhuma zona */
    g5_zones_init_default(&z);
    g5_touch_t far = {true, 10, 10, 50};
    assert(g5_zones_update(&z, &far) == G5_ZONE_NONE);

    /* Parse do trackpad: centro aproximado */
    uint8_t buf[5] = {1, 16, 0, 16, 80};
    g5_touch_t tp; g5_touch_parse(buf, &tp);
    assert(tp.pressed && tp.z == 80 && tp.x > 200 && tp.x < 320);

    /* Carga: debounce 10/5 */
    g5_charge_t c = {0};
    for (int i = 0; i < 9; i++) assert(!g5_charge_update(&c, true));
    assert(g5_charge_update(&c, true));
    for (int i = 0; i < 4; i++) assert(g5_charge_update(&c, false));
    assert(!g5_charge_update(&c, false));

    /* Analogico: centro e zona morta -> 128; extremos -> 0/255 */
    assert(g5_stick_to_byte(512) == 128);
    assert(g5_stick_to_byte(480) == 128 && g5_stick_to_byte(544) == 128);
    assert(g5_stick_to_byte(0) == 0 && g5_stick_to_byte(1023) == 255);
    assert(g5_stick_to_byte(768) > 128 && g5_stick_to_byte(256) < 128);


    /* v9: pinos 12-15 chegam ao chip (captura v8 D6=0xFF); bits
       duplicados p/ select/start/L4/R4 visiveis + originais altos */
    assert(g5_scan_buttons(0xFFFFFFFFu & ~(1u<<12)) == 0x00000001u);
    assert(g5_scan_buttons(0xFFFFFFFFu & ~(1u<<13)) == 0x00000002u);
    assert(g5_scan_buttons(0xFFFFFFFFu & ~(1u<<14)) == 0x00000004u);
    assert(g5_scan_buttons(0xFFFFFFFFu & ~(1u<<15)) == 0x00000008u);
    assert(g5_scan_buttons(0xFFFFFFFFu & ~(1u<<26)) == (1u<<13)); /* L3 sem duplicar */

    /* v7 direcional: baixo+esquerda presos desde o boot (captura v6).
       Repouso = neutro; cima = cima; direita = direita; depois que
       baixo/esquerda soltam, voltam a valer. */
    {
        g5_hat_filter_t hf = {0};
        uint32_t stuck = 0xFFFFFFFFu & ~((1u<<9)|(1u<<10));
        for (int i=0;i<5;i++) assert(g5_hat_filter_update(&hf, stuck) == 0);
        uint32_t up = stuck & ~(1u<<8); uint8_t h=0;
        for (int i=0;i<5;i++) h = g5_hat_filter_update(&hf, up);
        assert(h == 1);
        uint32_t right = stuck & ~(1u<<11);
        for (int i=0;i<5;i++) h = g5_hat_filter_update(&hf, right);
        assert(h == 3);
        for (int i=0;i<5;i++) h = g5_hat_filter_update(&hf, 0xFFFFFFFFu);
        assert(h == 0); /* soltou: presos limpos */
        uint32_t down = 0xFFFFFFFFu & ~(1u<<9);
        for (int i=0;i<5;i++) h = g5_hat_filter_update(&hf, down);
        assert(h == 5);
        assert(g5_hat_pressed_mask(down) == 4);
    }

    /* v7 analogico: ruido pequeno nao treme; salto grande atravessa */
    {
        g5_stick_filter_t f = {0};
        uint8_t v = g5_stick_filter_update(&f, 900);
        for (int i=0;i<20;i++) v = g5_stick_filter_update(&f, (i%2)?904:896);
        uint8_t v2 = v;
        for (int i=0;i<20;i++) v = g5_stick_filter_update(&f, (i%2)?896:904);
        assert(v == v2);
        for (int i=0;i<30;i++) v = g5_stick_filter_update(&f, 100);
        assert(v < 40);
    }

    /* v7 varredura LED: ordem 16,17,25; alto depois baixo; termina */
    {
        g5_led_scan_t ls = {0}; uint8_t pin; int8_t level;
        assert(g5_led_scan_step(&ls,&pin,&level) && pin==16 && level==1);
        for (int i=0;i<400;i++) g5_led_scan_step(&ls,&pin,&level);
        assert(pin==16 && level==0);
        for (int i=0;i<300;i++) g5_led_scan_step(&ls,&pin,&level);
        assert(pin==17);
        int n=0; while (g5_led_scan_step(&ls,&pin,&level)) n++;
        assert(level==-1 && n>0);
    }

    /* v10 log persistente: encode/decode + head do anel */
    {
        uint32_t w[2] = {42u, g5_log_encode_data(2u, 14u, 12345u)};
        g5_log_rec_t r;
        assert(g5_log_decode(w, &r) && r.seq==42u && r.type==2u && r.pin==14u && r.tick8ms==12345u);
        uint32_t erased[2] = {0xFFFFFFFFu, 0xFFFFFFFFu};
        assert(!g5_log_decode(erased, &r));
        uint32_t slots[8] = {0xFFFFFFFFu,0xFFFFFFFFu, 5u,g5_log_encode_data(2u,6u,10u),
                             9u,g5_log_encode_data(3u,6u,20u), 0xFFFFFFFFu,0xFFFFFFFFu};
        uint32_t mx=0;
        assert(g5_log_find_head(slots,4,&mx)==2 && mx==9u);
        uint32_t empty[4] = {0xFFFFFFFFu,0xFFFFFFFFu,0xFFFFFFFFu,0xFFFFFFFFu};
        assert(g5_log_find_head(empty,2,&mx)==-1 && mx==0u);
        /* SDL paddles: pinos 24/23/22/21 -> bits 24/25/26/27 */
        assert(g5_scan_buttons(0xFFFFFFFFu & ~(1u<<24)) == (1u<<24));
        assert(g5_scan_buttons(0xFFFFFFFFu & ~(1u<<23)) == (1u<<25));
        assert(g5_scan_buttons(0xFFFFFFFFu & ~(1u<<22)) == (1u<<26));
        assert(g5_scan_buttons(0xFFFFFFFFu & ~(1u<<21)) == (1u<<27));
    }
    printf("TODOS OS TESTES PASSARAM\n");
    return 0;
}

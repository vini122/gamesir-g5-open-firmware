/* Camada de hardware nRF52832 (registradores diretos, codigo proprio). */
#ifndef G5_HW_H
#define G5_HW_H
#include <stdint.h>
#include <stdbool.h>
#include "g5_core.h"

void g5_hw_init(void);                 /* GPIO pull-ups, I2C software, SAADC */
uint32_t g5_hw_gpio_in(void);
void g5_hw_power_hold_reassert(void); /* v22: P0.30 alto, PIN_CNF=3 original */
bool g5_hw_touch_read(g5_touch_t *out);/* le 5 bytes do trackpad (0x10) */
uint16_t g5_hw_saadc_read(uint8_t channel); /* 0..7, AIN0..AIN7 */
uint16_t g5_hw_saadc_read_vbat(void); /* 0.43: AIN7, ref interna, ganho 1/6, 40 us */
void g5_hw_saadc_burst(uint8_t channel, bool vdd_ref, uint16_t samples[8]); /* 0.44: burst calibrado, descarta 2 primeiras */
bool g5_hw_charge_pin(void);
void g5_hw_led_set(int index, bool on);/* no-op enquanto pino = -1 */
void g5_hw_usb_iap_enter(void);        /* pulso P0.01, P0.00 baixo */
void g5_hw_usb_iap_exit(void);         /* P0.00 alto */
void g5_hw_delay_us(uint32_t us);
void g5_hw_uart_rx_init(void); /* v22: UART0 RX P0.16 115200, so escuta, TX desligado */
unsigned g5_hw_uart_rx_read(uint8_t *buf, unsigned max); /* drena anel da IRQ */
void g5_hw_usb_a6_periodic(void);
void g5_hw_usb_a6_periodic_led(uint8_t led); /* 0.29 LED byte do frame A6 */
/* v23: frame A6 6A 02 00 10 9D, periodico como o original */

void g5_hw_power_off(void); /* 0.37 segurar Home desliga */
void g5_hw_boot_gate(void); /* 0.47 toque longo p/ ligar; carregador desligado so carrega */
#endif

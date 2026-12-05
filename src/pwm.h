/*
 * ATtiny85 RGB PWM driver (8 MHz internal clock).
 *
 *   R  PB1  OC1A  hardware PWM (Timer1)
 *   G  PB4  OC1B  hardware PWM (Timer1)
 *   B  PB3        software PWM (Timer0 compare interrupt)
 *
 * PB0/PB2 are left free for USI I2C (SDA/SCL). LEDs are common-anode, so
 * outputs are active-low.
 *
 * Both timers run at clk/8 with a 256-tick period (3.9 kHz). Every period
 * each channel's on-time is chosen by a sigma-delta modulator with 4
 * fractional bits, giving ~12-bit effective resolution; the dither pattern
 * repeats at 244 Hz or faster.
 */
#pragma once
#include <stdint.h>

void pwm_init(void);
/* Linear light per channel, Q16 (0..65535). */
void pwm_set_linear(uint16_t r, uint16_t g, uint16_t b);
/* Set by the PWM interrupt at ~100 Hz; clear it after handling. */
extern volatile uint8_t pwm_tick;

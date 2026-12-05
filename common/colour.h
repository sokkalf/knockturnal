/*
 * Portable RGB LED colour engine (AVR / host).  No hardware access: produces
 * linear-light duty values (Q16, 0..65535) for the PWM driver.
 *
 *   input colour : sRGB-encoded r,g,b 0..255 (what colour pickers give you)
 *   brightness   : 0..255, perceptually uniform (CIE L*)
 *   output       : linear duty per LED channel, white-balanced
 */
#pragma once
#include <stdint.h>

typedef struct { uint8_t r, g, b; } rgb8_t;

enum { FX_SOLID = 0, FX_PULSE = 1, FX_BLINK = 2 };

typedef struct {
    rgb8_t   col;
    uint8_t  bright;        /* peak brightness (perceptual) */
    uint8_t  bright_min;    /* trough brightness for pulse  */
    uint8_t  fx;
    uint16_t period_ticks;  /* effect period in ticks       */
    uint16_t t;             /* phase                        */
} colour_state_t;

/* White-balance gains, Q16. Measured on the bench: R 1.00, G 0.88, B 0.69 */
extern uint16_t colour_wb[3];

/* rgb + brightness -> linear duty [3] */
void colour_render(rgb8_t c, uint8_t bright, uint16_t out[3]);
/* advance one animation tick and render the current output */
void colour_tick(colour_state_t *s, uint16_t out[3]);

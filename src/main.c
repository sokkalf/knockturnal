/*
 * Knockturnal: ATtiny85 RGB notification LED.
 */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/sleep.h>
#include "pwm.h"
#include "colour.h"

/* Power-on self test: red, green, blue, white, then a slow white pulse. */
static const struct { uint8_t r, g, b, fx; uint16_t ticks; } selftest[] = {
    { 255,   0,   0, FX_SOLID, 50 },
    {   0, 255,   0, FX_SOLID, 50 },
    {   0,   0, 255, FX_SOLID, 50 },
    { 255, 255, 255, FX_SOLID, 50 },
    { 255, 255, 255, FX_PULSE, 0 },     /* forever */
};

int main(void) {
    pwm_init();
    set_sleep_mode(SLEEP_MODE_IDLE);
    sei();

    colour_state_t st = { {0, 0, 0}, 0, 0, FX_SOLID, 0, 0 };
    uint8_t step = 0; uint16_t left = 0;

    for (;;) {
        if (pwm_tick) {
            pwm_tick = 0;
            if (left == 0 && step < sizeof selftest / sizeof selftest[0]) {
                st = (colour_state_t){ { selftest[step].r, selftest[step].g, selftest[step].b },
                                       160, 0, selftest[step].fx, 300, 0 };
                left = selftest[step].ticks ? selftest[step].ticks : 0xFFFF;
                step++;
            }
            if (left != 0xFFFF) left--;
            uint16_t o[3];
            colour_tick(&st, o);
            pwm_set_linear(o[0], o[1], o[2]);
        }
        sleep_mode();
    }
}

/*
 * Knockturnal: ATtiny85 RGB notification LED, controlled over I2C.
 * See regs.h for the register map and pwm.h for the pin-out.
 */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/sleep.h>
#include "pwm.h"
#include "colour.h"
#include "twi_slave.h"

/* Power-on self test until the first I2C write: red, green, blue, white, off. */
static const rgb8_t selftest[] = { {255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {255, 255, 255}, {0, 0, 0} };
#define SELFTEST_TICKS 40               /* 0.4 s per colour */

static void regs_init(void) {
    twi_reg[REG_PERIOD_L] = 300 & 0xFF;          /* 3 s */
    twi_reg[REG_PERIOD_H] = 300 >> 8;
    for (uint8_t i = 0; i < 3; i++) {
        twi_reg[REG_WB_R_L + 2 * i] = colour_wb[i] & 0xFF;
        twi_reg[REG_WB_R_H + 2 * i] = colour_wb[i] >> 8;
    }
    twi_reg[REG_VERSION] = FW_VERSION;
    twi_reg[REG_ID] = FW_ID;
}

static void regs_apply(colour_state_t *st) {
    uint8_t r[NREGS];
    cli();
    for (uint8_t i = 0; i < NREGS; i++) r[i] = twi_reg[i];
    sei();
    for (uint8_t i = 0; i < 3; i++)
        colour_wb[i] = r[REG_WB_R_L + 2 * i] | (uint16_t)r[REG_WB_R_H + 2 * i] << 8;
    uint8_t fx = r[REG_MODE] <= FX_BLINK ? r[REG_MODE] : FX_SOLID;
    uint8_t lo = r[REG_BRIGHT_MIN] < r[REG_BRIGHT] ? r[REG_BRIGHT_MIN] : r[REG_BRIGHT];
    *st = (colour_state_t){ { r[REG_RED], r[REG_GREEN], r[REG_BLUE] }, r[REG_BRIGHT], lo, fx,
                            r[REG_PERIOD_L] | (uint16_t)r[REG_PERIOD_H] << 8, 0 };
}

int main(void) {
    regs_init();
    twi_init(TWI_ADDR);
    pwm_init();
    set_sleep_mode(SLEEP_MODE_IDLE);
    sei();

    colour_state_t st = { {0, 0, 0}, 0, 0, FX_SOLID, 0, 0 };
    uint8_t step = 0, left = 0;

    for (;;) {
        if (twi_poll_write()) {
            step = sizeof selftest / sizeof selftest[0];      /* end self test */
            regs_apply(&st);
        }
        if (pwm_tick) {
            pwm_tick = 0;
            if (step < sizeof selftest / sizeof selftest[0] && left-- == 0) {
                st = (colour_state_t){ selftest[step], 160, 0, FX_SOLID, 0, 0 };
                left = SELFTEST_TICKS - 1;
                step++;
            }
            uint16_t o[3];
            colour_tick(&st, o);
            pwm_set_linear(o[0], o[1], o[2]);
        }
        sleep_mode();
    }
}

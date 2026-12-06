/*
 * USI I2C slave for ATtiny85 (SDA = PB0, SCL = PB2) exposing a small
 * register file. Based on the AVR312 state machine.
 */
#pragma once
#include <stdint.h>
#include "regs.h"

extern volatile uint8_t twi_reg[NREGS];

void twi_init(uint8_t addr);
/* Returns 1 once per completed write transaction (after STOP) that changed
   registers. Call from the main loop. */
uint8_t twi_poll_write(void);

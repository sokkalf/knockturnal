/* Minimal register mocks so src/pwm.c can be unit-tested on the host. */
#pragma once
#include <stdint.h>
extern uint8_t PORTB, DDRB, PINB, TCNT0, OCR0A, TCCR0A, TCCR0B, TIMSK, TIFR,
               OCR1A, OCR1B, OCR1C, TCCR1, GTCCR, SREG;
#define _BV(b) (1u << (b))
enum { PB0, PB1, PB2, PB3, PB4, PB5 };
enum { OCIE0A = 4, OCF0A = 4, CS01 = 1, CS12 = 2, PWM1A = 6, COM1A1 = 5, PWM1B = 6, COM1B1 = 5 };

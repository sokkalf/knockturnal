#include "pwm.h"
#include <avr/io.h>
#include <avr/interrupt.h>

#define FRAC      4
#define TMAX      (255u << FRAC)    /* full scale: 255/256 on-time, like the Uno bench */
#define SOFT_PIN  PB3
#define SOFT_NMIN 8                 /* shortest soft pulse, in ticks (> ISR latency) */
#define TICK_DIV  39                /* 3906 Hz / 39 = 100.2 Hz */

volatile uint8_t pwm_tick;
static volatile uint16_t tgt[3];    /* on-time in 1/16 ticks, 0..TMAX */
static uint8_t acc[3];

/*
 * Sigma-delta step: pick an on-time n (ticks out of 256) for this period
 * so that the running average equals tgt/16. Only n == 0, n == 256 or
 * lo <= n <= hi are produced; the error from skipping other values is
 * carried in acc, so the average stays exact.
 */
static uint16_t sd(uint8_t c, uint8_t lo, uint16_t hi) {
    uint16_t s = tgt[c] + acc[c];
    uint16_t n = s >> FRAC;
    if (n > 256) n = 256;
    if (n < lo) n = 0;
    else if (n > hi && n < 256) n = hi;
    acc[c] = (uint8_t)(s - (n << FRAC));
    return n;
}

/*
 * Software channel. Each period is split at w: [0, w) in state s1 and
 * [w, 256) in state s2. For n <= 128 the pulse is ON for n ticks; above
 * that it is an OFF pulse of 256 - n ticks on an ON baseline, so w <= 128
 * and the rest of the period is free for computing the next one.
 *
 * Both edges are made by the first statement of the same ISR, so the
 * interrupt latency cancels and the pulse width is exact. Edges write
 * absolute pin levels (not toggles), so a missed or extra interrupt can
 * never leave the channel inverted.
 */
static uint8_t soft_port;           /* PORTB value to write at the next compare */
static uint8_t soft_port_w;         /* PORTB value for [w, 256) */
static uint8_t soft_w;              /* split point of the current period (0: no edge) */
static uint8_t soft_phase;          /* 0: next compare is t=0, 1: next is t=w */
static uint8_t tick_div;

static void plan_next_period(void) {
    /* hardware channels: OCR1x latches at Timer1 overflow */
    uint16_t n;
    n = sd(0, 2, 256); OCR1A = n ? 256 - n : 255;   /* LED on for 256-OCR; OCR = OCR1C -> always off */
    n = sd(1, 2, 256); OCR1B = n ? 256 - n : 255;

    n = sd(2, SOFT_NMIN, 256 - SOFT_NMIN);
    uint8_t on = PORTB & ~_BV(SOFT_PIN), off = PORTB | _BV(SOFT_PIN);
    if (n == 0)        { soft_w = 0;                 soft_port = off; }
    else if (n == 256) { soft_w = 0;                 soft_port = on;  }
    else if (n <= 128) { soft_w = n;                 soft_port = on;  soft_port_w = off; }
    else               { soft_w = (uint8_t)(256 - n); soft_port = off; soft_port_w = on; }
    soft_phase = 0;
    OCR0A = 0;

    if (++tick_div >= TICK_DIV) { tick_div = 0; pwm_tick = 1; }
}

ISR(TIMER0_COMPA_vect) {
    PORTB = soft_port;                      /* edge: same latency for t=0 and t=w */
    if (soft_phase == 0 && soft_w) {        /* at t=0, schedule the edge at t=w */
        soft_phase = 1;
        soft_port = soft_port_w;
        OCR0A = soft_w;
        if (TCNT0 < soft_w) return;
        /* delayed by another interrupt past w: end the pulse now rather
           than leaving the pin in the wrong state for a whole period */
        PORTB = soft_port;
        plan_next_period();
        TIFR = _BV(OCF0A);                  /* drop a match that raced the check */
        return;
    }
    plan_next_period();
}

void pwm_init(void) {
    PORTB |= _BV(PB1) | _BV(PB4) | _BV(SOFT_PIN);   /* LEDs off */
    DDRB  |= _BV(PB1) | _BV(PB4) | _BV(SOFT_PIN);
    soft_port = PORTB;

    /* Timer1: PWM A+B, clear OC1x on match / set at BOTTOM, TOP = OCR1C, clk/8 */
    OCR1A = OCR1B = 255;
    OCR1C = 255;
    TCCR1 = _BV(PWM1A) | _BV(COM1A1) | _BV(CS12);
    GTCCR = _BV(PWM1B) | _BV(COM1B1);

    /* Timer0: normal mode, clk/8, compare A interrupt drives the soft channel */
    TCCR0A = 0;
    TCCR0B = _BV(CS01);
    OCR0A = 0;
    TIMSK |= _BV(OCIE0A);
}

void pwm_set_linear(uint16_t r, uint16_t g, uint16_t b) {
    uint16_t t0 = (uint16_t)(((uint32_t)r * TMAX + 32768u) >> 16);
    uint16_t t1 = (uint16_t)(((uint32_t)g * TMAX + 32768u) >> 16);
    uint16_t t2 = (uint16_t)(((uint32_t)b * TMAX + 32768u) >> 16);
    uint8_t sreg = SREG; cli();
    tgt[0] = t0; tgt[1] = t1; tgt[2] = t2;
    SREG = sreg;
}

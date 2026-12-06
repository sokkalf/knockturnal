/*
 * Uno test bench, same PWM scheme planned for the ATtiny85:
 * 8-bit hardware fast-PWM (clk/8 -> 7.8 kHz) + per-period sigma-delta dither
 * with 4 fractional bits -> ~12-bit effective resolution (worst-case dither
 * pattern repeats at 488 Hz).
 *   R = D3 (OC2B), G = D5 (OC0B), B = D6 (OC0A); common anode, active-low.
 *
 * Serial 115200 8N1, line protocol (all numbers decimal):
 *   "L r g b"             raw linear duty per channel 0..65535
 *   "C r g b br"          solid colour: sRGB 0..255 + perceptual brightness 0..255
 *   "P r g b br min ms"   pulse (breathe) between br and min, period in ms
 *   "B r g b br min ms"   blink between br and min, period in ms
 *   "W wr wg wb"          set white-balance gains (Q16, 65535 = 1.0)
 *   "r g b"               (legacy) same as L
 * Replies "ok" or "err".
 */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <stdlib.h>
#include "colour.h"

#define FRAC 4
#define NMAX 255u                       /* max on-ticks per period (99.6%) */
#define TMAX (NMAX << FRAC)             /* 4080 */

static volatile uint16_t tgt[3];        /* on-time in 1/16 ticks, 0..TMAX */
static uint8_t acc[3];

static inline uint8_t sd(uint8_t c) {
    uint16_t s = tgt[c] + acc[c];
    acc[c] = s & ((1 << FRAC) - 1);
    return 255 - (uint8_t)(s >> FRAC);  /* non-inverting: pin HIGH (LED off) for OCR+1 ticks */
}
static volatile uint8_t tick;            /* animation tick flag, ~100 Hz */
ISR(TIMER0_OVF_vect) {                  /* new OCR values latch at next BOTTOM */
    static uint8_t div;
    OCR2B = sd(0); OCR0B = sd(1); OCR0A = sd(2);
    if (++div >= 78) { div = 0; tick = 1; }   /* 7812.5 Hz / 78 = 100.2 Hz */
}

void led_set_linear(uint16_t r, uint16_t g, uint16_t b) {
    uint16_t t[3] = {
        (uint16_t)(((uint32_t)r * TMAX + 32768) >> 16),
        (uint16_t)(((uint32_t)g * TMAX + 32768) >> 16),
        (uint16_t)(((uint32_t)b * TMAX + 32768) >> 16) };
    cli(); tgt[0] = t[0]; tgt[1] = t[1]; tgt[2] = t[2]; sei();
}

static void pwm_init(void) {
    PORTD |= _BV(PD3) | _BV(PD5) | _BV(PD6);
    DDRD  |= _BV(PD3) | _BV(PD5) | _BV(PD6);
    GTCCR = _BV(TSM) | _BV(PSRASY) | _BV(PSRSYNC);           /* halt prescalers to sync T0/T2 */
    TCCR0A = _BV(COM0A1) | _BV(COM0B1) | _BV(WGM01) | _BV(WGM00);
    TCCR0B = _BV(CS01);
    TCCR2A = _BV(COM2B1) | _BV(WGM21) | _BV(WGM20);
    TCCR2B = _BV(CS21);
    OCR0A = OCR0B = OCR2B = 255;
    TCNT0 = 0; TCNT2 = 0;
    TIMSK0 = _BV(TOIE0);
    GTCCR = 0;
}

static void uart_init(void) { UCSR0A = _BV(U2X0); UBRR0 = 16; UCSR0B = _BV(RXEN0) | _BV(TXEN0); UCSR0C = 3 << UCSZ00; }
static void uart_putc(char c) { while (!(UCSR0A & _BV(UDRE0))) ; UDR0 = c; }
static void uart_puts(const char *s) { while (*s) uart_putc(*s++); }

static uint8_t parse(char *p, long *v, uint8_t n) {
    char *e; uint8_t k = 0;
    while (k < n) { long x = strtol(p, &e, 10); if (e == p) break; v[k++] = x; p = e; }
    return k;
}
static uint8_t u8(long x) { return x < 0 ? 0 : x > 255 ? 255 : x; }
static uint16_t u16(long x) { return x < 0 ? 0 : x > 65535 ? 65535 : x; }

int main(void) {
    pwm_init(); uart_init(); sei();
    uart_puts("uno_pwm ready\r\n");
    colour_state_t st = { {0, 0, 0}, 0, 0, FX_SOLID, 0, 0 };
    uint8_t raw = 1;
    char line[64]; uint8_t len = 0;
    for (;;) {
        if (tick && !raw) {
            uint16_t o[3]; tick = 0;
            colour_tick(&st, o); led_set_linear(o[0], o[1], o[2]);
        }
        if (!(UCSR0A & _BV(RXC0))) continue;
        char c = UDR0;
        if (c == '\r') continue;
        if (c != '\n') { if (len < sizeof line - 1) line[len++] = c; continue; }
        line[len] = 0; len = 0;
        long v[6]; uint8_t ok = 0, n;
        char cmd = (line[0] >= 'A' && line[0] <= 'Z') ? line[0] : 'L';
        char *args = (cmd == line[0]) ? line + 1 : line;
        n = parse(args, v, 6);
        switch (cmd) {
        case 'L': if (n == 3) { raw = 1; led_set_linear(u16(v[0]), u16(v[1]), u16(v[2])); ok = 1; } break;
        case 'C': if (n == 4) { st = (colour_state_t){ {u8(v[0]), u8(v[1]), u8(v[2])}, u8(v[3]), 0, FX_SOLID, 0, 0 }; raw = 0; ok = 1; } break;
        case 'P': case 'B':
            if (n == 6) { st = (colour_state_t){ {u8(v[0]), u8(v[1]), u8(v[2])}, u8(v[3]), u8(v[4]),
                                                 cmd == 'P' ? FX_PULSE : FX_BLINK, u16((v[5] + 5) / 10), 0 };
                          if (st.bright_min > st.bright) st.bright_min = st.bright;
                          raw = 0; ok = 1; } break;
        case 'W': if (n == 3) { colour_wb[0] = u16(v[0]); colour_wb[1] = u16(v[1]); colour_wb[2] = u16(v[2]); ok = 1; } break;
        }
        uart_puts(ok ? "ok\r\n" : "err\r\n");
    }
}

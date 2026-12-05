/*
 * Host test for src/pwm.c: steps a virtual Timer0 through many periods and
 * checks that the time-averaged on-time of every channel matches the request.
 *   cc -Itest/mock -Isrc -o build/pwm_test test/pwm_test.c && build/pwm_test
 */
#include <stdio.h>
#include <stdlib.h>
#include "../src/pwm.c"

uint8_t PORTB, DDRB, PINB, TCNT0, OCR0A, TCCR0A, TCCR0B, TIMSK, TIFR,
        OCR1A, OCR1B, OCR1C, TCCR1, GTCCR, SREG;

/* Run `periods` PWM periods; an ISR is entered `late` ticks after its match
   with probability p_late (models other interrupts delaying it). */
static void run(long periods, double p_late, int late, double on[3]) {
    long acc_on[3] = {0, 0, 0};
    uint8_t ocr1a = OCR1A, ocr1b = OCR1B;        /* Timer1 latches at overflow */
    for (long p = 0; p < periods; p++) {
        ocr1a = OCR1A; ocr1b = OCR1B;
        acc_on[0] += ocr1a == 255 ? 0 : 256 - ocr1a;
        acc_on[1] += ocr1b == 255 ? 0 : 256 - ocr1b;
        int pending_at = -1;
        for (int t = 0; t < 256; t++) {
            if (t == OCR0A || (TIFR & _BV(OCF0A))) {
                TIFR &= ~_BV(OCF0A);
                pending_at = t + ((rand() < p_late * RAND_MAX) ? late : 0);
            }
            if (pending_at == t) {
                pending_at = -1;
                TCNT0 = t;
                /* a match on the tick the ISR moves OCR0A to sets the flag */
                uint8_t before = OCR0A;
                TIMER0_COMPA_vect();
                if (OCR0A != before && OCR0A == t) TIFR |= _BV(OCF0A);
            }
            if (!(PORTB & _BV(PB3))) acc_on[2]++;
        }
    }
    for (int c = 0; c < 3; c++) on[c] = (double)acc_on[c] / periods;
}

int main(void) {
    int fail = 0;
    pwm_init();
    const uint16_t levels[] = { 0, 1, 16, 40, 100, 300, 1000, 2000, 4000, 8000, 16000,
                                32000, 32768, 33000, 50000, 60000, 64000, 65000, 65535 };
    for (unsigned i = 0; i < sizeof levels / sizeof levels[0]; i++) {
        uint16_t v = levels[i];
        for (int lat = 0; lat < 2; lat++) {
            pwm_set_linear(v, 65535 - v, v);
            double on[3];
            run(2000, 0, 0, on);                     /* settle the modulators */
            run(20000, lat ? 0.02 : 0, 12, on);
            double want = (double)(uint16_t)(((uint32_t)v * TMAX + 32768u) >> 16) / 16;
            double want_g = (double)(uint16_t)(((uint32_t)(65535 - v) * TMAX + 32768u) >> 16) / 16;
            double eb = on[2] - want, er = on[0] - want, eg = on[1] - want_g;
            /* soft channel: late ISRs (2% of periods, 12 ticks) may shorten pulses slightly */
            double tol_soft = lat ? 0.3 : 0.01;
            int bad = (er > 0.01 || er < -0.01 || eg > 0.01 || eg < -0.01 || eb > tol_soft || eb < -tol_soft);
            printf("%5u %s  R %8.3f (%+.3f)  G %8.3f (%+.3f)  B %8.3f (%+.3f)%s\n", v, lat ? "late" : "    ",
                   on[0], er, on[1], eg, on[2], eb, bad ? "  FAIL" : "");
            fail |= bad;
        }
    }
    printf(fail ? "FAILED\n" : "all ok\n");
    return fail;
}

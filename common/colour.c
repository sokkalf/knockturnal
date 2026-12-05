#include "colour.h"
#include "colour_luts.h"

uint16_t colour_wb[3] = { 65535, 57541, 45220 };   /* 1.000, 0.878, 0.690 */

static inline uint16_t mul16(uint16_t a, uint16_t b) {          /* Q16 multiply, rounded */
    return (uint16_t)(((uint32_t)a * b + 32768u) >> 16);
}

void colour_render(rgb8_t c, uint8_t bright, uint16_t out[3]) {
    /* Dim by scaling linear light: keeps chromaticity constant at any brightness. */
    uint16_t k = pgm_read_word(&lut_lstar[bright]);
    const uint8_t in[3] = { c.r, c.g, c.b };
    for (uint8_t i = 0; i < 3; i++)
        out[i] = mul16(mul16(pgm_read_word(&lut_srgb[in[i]]), k), colour_wb[i]);
}

void colour_tick(colour_state_t *s, uint16_t out[3]) {
    uint8_t br = s->bright;
    if (s->fx != FX_SOLID && s->period_ticks) {
        uint8_t ph = (uint8_t)(((uint32_t)s->t << 8) / s->period_ticks);
        if (s->fx == FX_PULSE) {
            /* modulate in perceptual (L*) space -> evenly "breathing" fade */
            uint8_t w = pgm_read_byte(&lut_wave[ph]);
            br = s->bright_min + (uint8_t)(((uint16_t)(s->bright - s->bright_min) * w + 127) / 255);
        } else {
            br = ph < 128 ? s->bright : s->bright_min;
        }
        if (++s->t >= s->period_ticks) s->t = 0;
    }
    colour_render(s->col, br, out);
}

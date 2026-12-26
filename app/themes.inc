/* SPDX-License-Identifier: MPL-2.0 */
/* The screen's colours, GLO > THEME. Each is a Base16 scheme (github.com/tinted-theming/schemes): one ground, four steps
 * from it to the text, and accents that belong together. PHTHALO is this firmware's own, on phthalo green. The greys here
 * are lightened where a scheme's own would be too faint for print this small: what each must keep to is checked by the
 * simulator (app_expect "colors_too_close"). Part of app.c, before screen.inc. */
#include "theme_data.h"
#define NTHEMES (sizeof THEMES / sizeof THEMES[0])
static uint16_t th_bg, th_fg, th_eng[PL_ENGINES];
#undef C_BLACK
#undef C_WHITE
#define C_BLACK th_bg
#define C_WHITE th_fg
static uint16_t rgb16(uint32_t c) { return RGB(c >> 16 & 255u, c >> 8 & 255u, c & 255u); }
static void theme_set(uint32_t i)
{
    const theme_t *t = &THEMES[i % NTHEMES];
    uint32_t k;
    C_LINE = rgb16(t->line), C_DIM = rgb16(t->dim), C_GRAY = rgb16(t->gray), C_AMB = C_HI = rgb16(t->hi);
    th_bg = rgb16(t->bg), th_fg = rgb16(t->fg);
    for (k = 0; k < PL_ENGINES; k++)
        th_eng[k] = rgb16(t->eng[k]);
}
static uint16_t blend(uint16_t a, uint16_t b, int32_t q)       /* from a, q / 32 of the way to b */
{
    const int32_t r = a >> 11, g = a >> 5 & 63, l = a & 31;
    return (uint16_t)((r + ((((b >> 11) - r) * q + 16) >> 5)) << 11 | (g + ((((b >> 5 & 63) - g) * q + 16) >> 5)) << 5 | (l + ((((b & 31) - l) * q + 16) >> 5)));
}
#ifdef PLAT_HOST
static float lum(uint32_t c)
{
    float v = 0.0f;
    static const float W[3] = {0.2126f, 0.7152f, 0.0722f};
    uint32_t i;
    for (i = 0; i < 3u; i++) {
        const float x = (float)(c >> (16u - 8u * i) & 255u) / 255.0f;
        v += W[i] * (x <= 0.04045f ? x / 12.92f : fm_powf((x + 0.055f) / 1.055f, 2.4f));
    }
    return v;
}
static float contrast(uint32_t a, uint32_t b)
{
    const float x = lum(a), y = lum(b);
    return x > y ? (x + 0.05f) / (y + 0.05f) : (y + 0.05f) / (x + 0.05f);
}
#endif
static int theme_fails(void)             /* text 10 to 1 on the ground, labels 6, accents and engines 4.5, marks 2.2 */
{
    int bad = 0;
#ifdef PLAT_HOST
    uint32_t i, k;
    for (i = 0; i < NTHEMES; i++) {
        const theme_t *t = &THEMES[i];
        const struct { const char *what; uint32_t c; float least; } C[4] = {{"text", t->fg, 10.0f}, {"labels", t->gray, 6.0f}, {"accent", t->hi, 4.5f}, {"marks", t->dim, 2.2f}};
        for (k = 0; k < 4u; k++)
            if (contrast(C[k].c, t->bg) < C[k].least) printf("  %s: %s %.1f to 1\n", t->name, C[k].what, contrast(C[k].c, t->bg)), bad++;
        for (k = 0; k < PL_ENGINES; k++)
            if (contrast(t->eng[k], t->bg) < 4.5f) printf("  %s: engine %u %.1f to 1\n", t->name, k, contrast(t->eng[k], t->bg)), bad++;
        if (contrast(t->gray, t->line) < 4.5f) printf("  %s: labels on cards %.1f to 1\n", t->name, contrast(t->gray, t->line)), bad++;
    }
#endif
    return bad;
}

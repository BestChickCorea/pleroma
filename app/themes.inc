/* SPDX-License-Identifier: MPL-2.0 */
/* The screen's colours, GLO > THEME. Each is a Base16 scheme (github.com/tinted-theming/schemes): one ground, four steps
 * from it to the text, and accents that belong together. PHTHALO is this firmware's own, on phthalo green. The greys here
 * are lightened where a scheme's own would be too faint for print this small: what each must keep to is checked by the
 * simulator (app_expect "colors_too_close"). Part of app.c, before screen.inc. */
typedef struct {
    const char *name;
    uint32_t bg, line, dim, gray, fg, hi;            /* the ground; cards; marks; labels; text; the accent */
    uint32_t eng[PL_ENGINES];                        /* the five engines, by hue; their marks differ in shape too */
} theme_t;
static const theme_t THEMES[] = {
    {"PHTHALO", 0x0C2A1D, 0x17402D, 0x4A8063, 0xA5CDB5, 0xF2FBF4, 0x7EE8A0, {0xFF9E80, 0xFFE07A, 0x8DF0A8, 0xE8F4EC, 0xF2A8E8}},
    {"GRUVBOX", 0x282828, 0x3C3836, 0x7C6F64, 0xC8B89A, 0xFBF1C7, 0xFABD2F, {0xFE8019, 0xFABD2F, 0xB8BB26, 0xEBDBB2, 0xE3A0B2}},
    {"NORD", 0x2E3440, 0x3B4252, 0x6C7A96, 0xC3CCDB, 0xECEFF4, 0x88C0D0, {0xE09A80, 0xEBCB8B, 0xA3BE8C, 0xE5E9F0, 0xCFA6C8}},
    {"OCEAN", 0x2B303B, 0x343D46, 0x6C7889, 0xB8BFCA, 0xEFF1F5, 0x96C5C2, {0xE0957A, 0xEBCB8B, 0xA3BE8C, 0xDFE1E8, 0xC9A3C4}},
    {"SOLARIZED", 0x002B36, 0x073642, 0x4F7079, 0xA9B7B7, 0xFDF6E3, 0x2AC3B5, {0xF08050, 0xD9A81E, 0x9FB51A, 0xEEE8D5, 0xF07CB4}},
    {"TOMORROW", 0x1D1F21, 0x2F3236, 0x6E7276, 0xB9BBB8, 0xFFFFFF, 0x81C0E0, {0xDE935F, 0xF0C674, 0xB5BD68, 0xE0E0E0, 0xC9A8D4}},
    {"HIGH DARK", 0x000000, 0x303030, 0x8A8A8A, 0xE6E6E6, 0xFFFFFF, 0x6BFF9E, {0xFF9A6B, 0xFFE600, 0x6BFF9E, 0xFFFFFF, 0xFF9CF0}},
    {"PAPER", 0xF6F5EC, 0xDDE3D6, 0x7E9486, 0x3D5647, 0x0C2A1D, 0x0B6B43, {0xA83C10, 0x7A5600, 0x1D6B2A, 0x2A3A33, 0x9A2084}}};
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

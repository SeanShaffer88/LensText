/* Deterministic screenshot-style test fixtures.
 *
 * No image loader and no opaque binary files: each fixture is rendered
 * in memory from a tiny 5x7 bitmap font (glyphs below), so the cases are
 * reproducible on every machine and reviewable in a diff.
 *
 * Cases mirror real Snipit captures:
 *   ui_light   - dark text on a light UI background
 *   dark_mode  - light text on a near-black background
 *   small_text - 1x glyphs (7px tall), the hard case for OCR
 *   mixed_lang - two languages on one line (French + English words)
 */
#ifndef LENSTEXT_TEST_FIXTURES_H
#define LENSTEXT_TEST_FIXTURES_H

#include <stdint.h>
#include <string.h>

typedef struct {
    const char* name;
    const char* text;       /* text rendered into the image */
    const char* expect;     /* word a real OCR engine should find, or NULL */
    int scale;              /* glyph scale factor */
    int dark;               /* 1 = light text on dark background */
    uint32_t width;
    uint32_t height;
} LenstextFixture;

/* 5x7 glyphs, 7 rows of 5 bits. Only the letters the fixtures use. */
static const char* lenstext_fixture_glyph(char c, int row)
{
    static const char* const glyphs[][7] = {
        { "01110","10001","10001","11111","10001","10001","10001" }, /* A */
        { "11110","10001","10001","11110","10001","10001","11110" }, /* B */
        { "01110","10001","10000","10000","10000","10001","01110" }, /* C */
        { "11100","10010","10001","10001","10001","10010","11100" }, /* D */
        { "11111","10000","10000","11110","10000","10000","11111" }, /* E */
        { "11111","10000","10000","11110","10000","10000","10000" }, /* F */
        { "01110","10001","10000","10111","10001","10001","01111" }, /* G */
        { "10001","10001","10001","11111","10001","10001","10001" }, /* H */
        { "00000","00000","00000","00000","00000","00000","00000" }, /* space */
        { "01110","00100","00100","00100","00100","00100","01110" }, /* I */
        { "00111","00010","00010","00010","00010","10010","01100" }, /* J */
        { "10000","10000","10000","10000","10000","10000","11111" }, /* L */
        { "10001","11001","10101","10011","10001","10001","10001" }, /* N */
        { "01110","10001","10001","10001","10001","10001","01110" }, /* O */
        { "11110","10001","10001","11110","10000","10000","10000" }, /* P */
        { "11110","10001","10001","11110","10100","10010","10001" }, /* R */
        { "01111","10000","10000","01110","00001","00001","11110" }, /* S */
        { "10001","10001","10001","10001","10001","10001","01110" }, /* U */
        { "10001","10001","10001","10001","10001","01010","00100" }, /* V */
        { "10001","10001","10001","10101","10101","10101","01010" }, /* W */
    };
    static const char index[] = "ABCDEFGH IJLNOPRSUVW";
    const char* hit = strchr(index, c);
    if (!hit)
        return "00000";
    return glyphs[hit - index][row];
}

#define LENSTEXT_FIXTURE_PAD 10

static void lenstext_fixture_size(const LenstextFixture* f,
                                  uint32_t* out_w, uint32_t* out_h)
{
    size_t len = strlen(f->text);
    *out_w = (uint32_t)(LENSTEXT_FIXTURE_PAD * 2 + len * 6 * (size_t)f->scale);
    *out_h = (uint32_t)(LENSTEXT_FIXTURE_PAD * 2 + 7 * (size_t)f->scale);
}

/* Render into a caller buffer of width*height*4 bytes (RGBA, opaque). */
static void lenstext_fixture_render(const LenstextFixture* f, uint8_t* rgba)
{
    uint32_t w, h, x, y;
    uint8_t bg = f->dark ? 16 : 245;
    uint8_t fg = f->dark ? 240 : 20;
    size_t i;
    lenstext_fixture_size(f, &w, &h);
    for (y = 0; y < h; y++) {
        for (x = 0; x < w; x++) {
            uint8_t* px = rgba + ((size_t)y * w + x) * 4;
            px[0] = px[1] = px[2] = bg;
            px[3] = 255;
        }
    }
    for (i = 0; f->text[i]; i++) {
        int gx, gy, sx, sy;
        for (gy = 0; gy < 7; gy++) {
            const char* rowbits = lenstext_fixture_glyph(f->text[i], gy);
            for (gx = 0; gx < 5; gx++) {
                if (rowbits[gx] != '1')
                    continue;
                for (sy = 0; sy < f->scale; sy++) {
                    for (sx = 0; sx < f->scale; sx++) {
                        uint32_t px_x = LENSTEXT_FIXTURE_PAD +
                            (uint32_t)(i * 6 * (size_t)f->scale) +
                            (uint32_t)(gx * f->scale + sx);
                        uint32_t px_y = LENSTEXT_FIXTURE_PAD +
                            (uint32_t)(gy * f->scale + sy);
                        uint8_t* px = rgba + ((size_t)px_y * w + px_x) * 4;
                        px[0] = px[1] = px[2] = fg;
                        px[3] = 255;
                    }
                }
            }
        }
    }
}

static const LenstextFixture lenstext_fixtures[] = {
    { "ui_light",   "HELLO WORLD",  "HELLO",   3, 0, 0, 0 },
    { "dark_mode",  "OPEN FILE",    "OPEN",    3, 1, 0, 0 },
    { "small_text", "SAVE",         "SAVE",    1, 0, 0, 0 },
    { "mixed_lang", "BONJOUR HELLO", "HELLO",  3, 0, 0, 0 },
};

#define LENSTEXT_FIXTURE_COUNT \
    (sizeof(lenstext_fixtures) / sizeof(lenstext_fixtures[0]))

#endif

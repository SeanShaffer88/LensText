#include "lenstext.h"
#include "../src/preprocess.h"
#include "fixtures/fixtures.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;

#define CHECK(cond, msg) do { \
    if (cond) { printf("PASS: %s\n", msg); } \
    else { printf("FAIL: %s\n", msg); failures++; } \
} while (0)

static double mean_brightness(const uint8_t* rgba, uint32_t w, uint32_t h)
{
    double sum = 0.0;
    uint32_t i, n = w * h;
    for (i = 0; i < n; i++)
        sum += rgba[(size_t)i * 4];
    return n ? sum / n : 0.0;
}

int main(void)
{
    LenstextConfig cfg;
    LenstextEngine* eng = NULL;
    LenstextStatus st;
    size_t fi;
    int ocr_available = 1;

    memset(&cfg, 0, sizeof(cfg));
    cfg.struct_size = sizeof(cfg);
    cfg.language = "eng";
    /* A zeroed config leaves enable_preprocessing at 0 (off), which is
       not the documented host usage (ABI.md / INTEGRATION.md set it
       to 1). The OCR assertions below are meant to exercise the
       library's own pipeline — inversion for dark_mode and the
       small-capture upscale — so enable it explicitly. Without this,
       dark_mode OCR ran on the raw dark image and read "OPEN" as
       "OPEM" while the preprocessed image reads it correctly. */
    cfg.enable_preprocessing = 1;
    st = lenstext_create(&cfg, &eng);
    if (st == LENSTEXT_ERR_MODEL_MISSING) {
        /* Tesseract build without tessdata on this machine: shape and
           preprocessing checks still run; OCR assertions are skipped. */
        printf("SKIP: no OCR model (%s)\n", lenstext_last_error());
        ocr_available = 0;
    } else if (st != LENSTEXT_OK) {
        printf("FAIL: lenstext_create returned %d\n", (int)st);
        return 1;
    }

    for (fi = 0; fi < LENSTEXT_FIXTURE_COUNT; fi++) {
        const LenstextFixture* f = &lenstext_fixtures[fi];
        uint32_t w, h;
        uint8_t* rgba;
        LenstextGrayImage img;
        double mean;
        char msg[128];

        lenstext_fixture_size(f, &w, &h);
        rgba = (uint8_t*)malloc((size_t)w * h * 4);
        if (!rgba) {
            printf("FAIL: out of memory rendering %s\n", f->name);
            failures++;
            continue;
        }
        lenstext_fixture_render(f, rgba);

        snprintf(msg, sizeof(msg), "%s: rendered size matches glyph layout", f->name);
        CHECK(w > 20 && h == (uint32_t)(20 + 7 * f->scale), msg);

        mean = mean_brightness(rgba, w, h);
        snprintf(msg, sizeof(msg), "%s: %s background brightness",
                 f->name, f->dark ? "dark" : "light");
        CHECK(f->dark ? (mean < 80.0) : (mean > 180.0), msg);

        snprintf(msg, sizeof(msg), "%s: preprocessing accepts fixture", f->name);
        if (lenstext_preprocess_rgba(rgba, w, h, w * 4, 1, &img)) {
            CHECK(1, msg);
            lenstext_gray_free(&img);
        } else {
            CHECK(0, msg);
        }

        if (ocr_available && eng) {
            char* json = NULL;
            st = lenstext_ocr_rgba(eng, rgba, w, h, w * 4, &json);
            if (st == LENSTEXT_ERR_UNSUPPORTED) {
                /* Stub backend: shape checks above are the contract. */
                snprintf(msg, sizeof(msg), "%s: stub backend reports UNSUPPORTED", f->name);
                CHECK(1, msg);
            } else {
                snprintf(msg, sizeof(msg), "%s: OCR succeeds", f->name);
                CHECK(st == LENSTEXT_OK && json != NULL, msg);
                if (json) {
                    snprintf(msg, sizeof(msg), "%s: JSON has version/blocks/engine fields", f->name);
                    CHECK(strstr(json, "\"version\":\"1.0\"") &&
                          strstr(json, "\"blocks\":[") &&
                          strstr(json, "\"engine\":") &&
                          strstr(json, "\"image\":{"), msg);
                    if (f->expect) {
                        snprintf(msg, sizeof(msg), "%s: OCR finds \"%s\"", f->name, f->expect);
                        CHECK(strstr(json, f->expect) != NULL, msg);
                    }
                    lenstext_free_string(json);
                }
            }
        }
        free(rgba);
    }

    lenstext_destroy(eng);
    printf(failures ? "FIXTURES: %d FAILURES\n" : "FIXTURES: ALL PASS\n", failures);
    return failures ? 1 : 0;
}

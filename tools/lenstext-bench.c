/* lenstext-bench: time lenstext_ocr_rgba at common screenshot sizes.
 *
 *   lenstext-bench [iterations]
 *
 * Input is a deterministic synthetic pattern (alternating text-like
 * blocks on a light background). With the stub backend this measures
 * ABI + dispatch overhead only; with the Tesseract backend it measures
 * preprocessing + real OCR. The output says which engine ran.
 */
#include "lenstext.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(_WIN32)
#include <windows.h>
static double now_ms(void)
{
    static LARGE_INTEGER freq = {0};
    LARGE_INTEGER now;
    if (freq.QuadPart == 0)
        QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&now);
    return (double)now.QuadPart * 1000.0 / (double)freq.QuadPart;
}
#else
#include <time.h>
static double now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}
#endif

static uint8_t* make_pattern(uint32_t w, uint32_t h)
{
    uint8_t* rgba = (uint8_t*)malloc((size_t)w * h * 4);
    uint32_t x, y;
    if (!rgba)
        return NULL;
    for (y = 0; y < h; y++) {
        for (x = 0; x < w; x++) {
            uint8_t* px = rgba + ((size_t)y * w + x) * 4;
            /* Text-like: dark glyphs in 5px-wide runs on a light ground,
               in lines 12px apart. */
            int glyph = ((x / 6) % 2 == 0) && ((y % 16) >= 3 && (y % 16) <= 10);
            uint8_t v = glyph ? 30 : 240;
            px[0] = px[1] = px[2] = v;
            px[3] = 255;
        }
    }
    return rgba;
}

int main(int argc, char** argv)
{
    static const uint32_t sizes[][2] = {
        { 200, 50 }, { 800, 200 }, { 1920, 1080 }
    };
    int iterations = 20;
    size_t si;
    LenstextConfig cfg;
    LenstextEngine* eng = NULL;
    LenstextStatus st;

    if (argc > 1)
        iterations = atoi(argv[1]);
    if (iterations <= 0)
        iterations = 20;

    memset(&cfg, 0, sizeof(cfg));
    cfg.struct_size = sizeof(cfg);
    cfg.language = "eng";
    cfg.enable_preprocessing = 1;
    st = lenstext_create(&cfg, &eng);
    if (st != LENSTEXT_OK) {
        fprintf(stderr, "bench: engine init failed (%d): %s\n",
                (int)st, lenstext_last_error());
        return 1;
    }

    printf("lenstext-bench: version %s, %d iterations per size\n",
           lenstext_version(), iterations);
    for (si = 0; si < sizeof(sizes) / sizeof(sizes[0]); si++) {
        uint32_t w = sizes[si][0], h = sizes[si][1];
        uint8_t* rgba = make_pattern(w, h);
        double t0, total;
        int it;
        LenstextStatus last = LENSTEXT_OK;
        if (!rgba) {
            fprintf(stderr, "bench: out of memory at %ux%u\n", w, h);
            lenstext_destroy(eng);
            return 1;
        }
        /* One warm-up call, then the timed loop. */
        {
            char* json = NULL;
            last = lenstext_ocr_rgba(eng, rgba, w, h, w * 4, &json);
            lenstext_free_string(json);
        }
        t0 = now_ms();
        for (it = 0; it < iterations; it++) {
            char* json = NULL;
            last = lenstext_ocr_rgba(eng, rgba, w, h, w * 4, &json);
            lenstext_free_string(json);
        }
        total = now_ms() - t0;
        free(rgba);
        printf("size=%ux%u total_ms=%.2f per_call_ms=%.3f status=%d\n",
               w, h, total, total / iterations, (int)last);
    }
    lenstext_destroy(eng);
    return 0;
}

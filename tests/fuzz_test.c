#include "lenstext.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t rng_state = 0x12345678u;

static uint32_t rng(void)
{
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return rng_state;
}

int main(int argc, char** argv)
{
    LenstextConfig cfg;
    LenstextEngine* eng = NULL;
    int i;
    int crashes = 0;
    /* Iteration count is an argument so CMake can scale it by
       backend: the stub answers in microseconds, but every fuzz
       iteration against the real Tesseract backend is a full OCR
       call on a noise image, and 20000 of them held the Windows
       Tesseract CI job in its Test step for tens of minutes. The
       Tesseract build passes a smaller count (see CMakeLists.txt);
       the stub keeps the full count. */
    int iterations = 20000;
    if (argc > 1) {
        int n = atoi(argv[1]);
        if (n > 0)
            iterations = n;
    }

    memset(&cfg, 0, sizeof(cfg));
    cfg.struct_size = sizeof(cfg);
    if (lenstext_create(&cfg, &eng) != LENSTEXT_OK) {
        printf("FUZZ: engine create failed: %s\n", lenstext_last_error());
        return 1;
    }

    for (i = 0; i < iterations; i++) {
        uint32_t w = rng() % 300;
        uint32_t h = rng() % 300;
        uint32_t stride = (rng() % 2) ? w * 4 + (rng() % 16) : w * 4;
        size_t sz;
        uint8_t* buf;
        char* json = NULL;
        LenstextStatus st;
        if (w == 0) w = 1;
        if (h == 0) h = 1;
        if (stride < w * 4u)
            continue;
        sz = (size_t)stride * h;
        buf = (uint8_t*)malloc(sz ? sz : 1);
        if (!buf)
            continue;
        for (size_t j = 0; j < sz; j++)
            buf[j] = (uint8_t)rng();
        st = lenstext_ocr_rgba(eng, buf, w, h, stride, &json);
        if (st == LENSTEXT_OK && json) {
            if (json[0] != '{')
                crashes++;
            lenstext_free_string(json);
        } else if (json) {
            crashes++;
        }
        free(buf);
        if (i % 5 == 0) {
            st = lenstext_ocr_rgba(eng, NULL, w, h, stride, &json);
            if (st != LENSTEXT_ERR_INVALID_ARG)
                crashes++;
        }
    }

    lenstext_destroy(eng);
    printf(crashes ? "FUZZ: %d PROBLEMS\n" : "FUZZ: ALL PASS (%d iterations)\n",
           crashes ? crashes : iterations);
    return crashes ? 1 : 0;
}

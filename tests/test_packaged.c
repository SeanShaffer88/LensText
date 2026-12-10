/* test_packaged: prove a packaged LensText build reads known text.
 *
 * This tool loads lenstext.dll at run time (the same loader Snipit
 * uses), so it tests the shipped DLL and its shipped model, not a
 * library linked into a test tree. It never skips: a missing model is
 * a failure in recognize mode.
 *
 * Modes:
 *   recognize <dll> <model_dir>
 *       Create an engine on <model_dir> and assert each fixture's
 *       known word is read (light HELLO, dark OPEN, small SAVE,
 *       mixed HELLO). Exit 1 on any miss or on create failure.
 *   missing <dll> <empty_dir>
 *       Create must fail with LENSTEXT_ERR_MODEL_MISSING and an error
 *       that names eng.traineddata and says the file was not found.
 *   damaged <dll> <dir_with_truncated_eng>
 *       Create must fail and the error must name eng.traineddata and
 *       say the file is corrupt or unreadable. A damaged model must
 *       not be reported as missing.
 *   bench <dll> <model_dir> [rounds]
 *       Print startup time, per-fixture OCR time, accuracy (known
 *       word found or not), and peak working set, as key=value lines.
 *       Used for the real numbers in docs/PERFORMANCE.md.
 */
#include "lenstext.h"
#include "../integration/lenstext_loader.h"
#include "fixtures/fixtures.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#include <windows.h>
#include <psapi.h>
static double now_ms(void)
{
    static LARGE_INTEGER freq = {0};
    LARGE_INTEGER now;
    if (freq.QuadPart == 0)
        QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&now);
    return (double)now.QuadPart * 1000.0 / (double)freq.QuadPart;
}
static long peak_working_set_kb(void)
{
    PROCESS_MEMORY_COUNTERS pmc;
    if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc)))
        return (long)(pmc.PeakWorkingSetSize / 1024);
    return -1;
}
#else
#include <time.h>
static double now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}
static long peak_working_set_kb(void)
{
    FILE* f = fopen("/proc/self/status", "r");
    char line[256];
    long kb = -1;
    if (!f)
        return -1;
    while (fgets(line, sizeof(line), f)) {
        if (sscanf(line, "VmHWM: %ld kB", &kb) == 1)
            break;
    }
    fclose(f);
    return kb;
}
#endif

static LenstextStatus create_on(LenstextApi* api, const char* model_dir,
                                LenstextEngine** out)
{
    LenstextConfig cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.struct_size = sizeof(cfg);
    cfg.language = "eng";
    cfg.model_dir = model_dir;
    cfg.enable_preprocessing = 1;
    return api->create(&cfg, out);
}

static int run_fixture(LenstextApi* api, LenstextEngine* eng,
                       const LenstextFixture* f, double* out_ms)
{
    uint32_t w, h;
    uint8_t* rgba;
    char* json = NULL;
    LenstextStatus st;
    double t0;
    int ok;
    lenstext_fixture_size(f, &w, &h);
    rgba = (uint8_t*)malloc((size_t)w * h * 4);
    if (!rgba)
        return 0;
    lenstext_fixture_render(f, rgba);
    t0 = now_ms();
    st = api->ocr_rgba(eng, rgba, w, h, w * 4, &json);
    if (out_ms)
        *out_ms = now_ms() - t0;
    ok = (st == LENSTEXT_OK && json && f->expect &&
          strstr(json, f->expect) != NULL);
    if (json)
        api->free_string(json);
    free(rgba);
    return ok;
}

int main(int argc, char** argv)
{
    LenstextApi api;
    LenstextEngine* eng = NULL;
    LenstextStatus st;
    const char* mode;
    size_t fi;
    int failures = 0;

    if (argc < 4) {
        fprintf(stderr,
                "usage: test_packaged <recognize|missing|damaged|bench> "
                "<dll> <model_dir> [rounds]\n");
        return 2;
    }
    mode = argv[1];
    if (lenstext_load(&api, argv[2]) != 0) {
        printf("FAIL: could not load DLL '%s'\n", argv[2]);
        return 1;
    }

    if (strcmp(mode, "missing") == 0) {
        const char* err;
        st = create_on(&api, argv[3], &eng);
        err = api.last_error();
        if (st == LENSTEXT_ERR_MODEL_MISSING && err &&
            strstr(err, "eng.traineddata") && strstr(err, "not found")) {
            printf("PASS: missing model gives a clear not-found error\n");
        } else {
            printf("FAIL: missing model: status=%d error=%s\n",
                   (int)st, err ? err : "(none)");
            failures++;
        }
        if (eng)
            api.destroy(eng);
        lenstext_unload(&api);
        return failures ? 1 : 0;
    }

    if (strcmp(mode, "damaged") == 0) {
        const char* err;
        st = create_on(&api, argv[3], &eng);
        err = api.last_error();
        if (st != LENSTEXT_OK && st != LENSTEXT_ERR_MODEL_MISSING && err &&
            strstr(err, "eng.traineddata") &&
            strstr(err, "corrupt or unreadable")) {
            printf("PASS: damaged model gives a clear corrupt error\n");
        } else {
            printf("FAIL: damaged model: status=%d error=%s\n",
                   (int)st, err ? err : "(none)");
            failures++;
        }
        if (eng)
            api.destroy(eng);
        lenstext_unload(&api);
        return failures ? 1 : 0;
    }

    if (strcmp(mode, "bench") == 0) {
        int rounds = argc > 4 ? atoi(argv[4]) : 5;
        double t0 = now_ms();
        double startup_ms;
        if (rounds <= 0)
            rounds = 5;
        st = create_on(&api, argv[3], &eng);
        startup_ms = now_ms() - t0;
        if (st != LENSTEXT_OK || !eng) {
            printf("FAIL: bench create failed (%d): %s\n",
                   (int)st, api.last_error());
            return 1;
        }
        printf("engine=tesseract version=%s\n", api.version());
        printf("startup_ms=%.2f\n", startup_ms);
        for (fi = 0; fi < LENSTEXT_FIXTURE_COUNT; fi++) {
            const LenstextFixture* f = &lenstext_fixtures[fi];
            double best = -1.0;
            int hits = 0, r;
            for (r = 0; r < rounds; r++) {
                double ms = 0.0;
                if (run_fixture(&api, eng, f, &ms)) {
                    hits++;
                    if (best < 0.0 || ms < best)
                        best = ms;
                }
            }
            printf("fixture=%s expect=%s hits=%d rounds=%d best_ms=%.2f\n",
                   f->name, f->expect ? f->expect : "(none)",
                   hits, rounds, best);
        }
        printf("peak_working_set_kb=%ld\n", peak_working_set_kb());
        api.destroy(eng);
        lenstext_unload(&api);
        return 0;
    }

    /* recognize: no skip path. A missing model fails here. */
    st = create_on(&api, argv[3], &eng);
    if (st != LENSTEXT_OK || !eng) {
        printf("FAIL: packaged create failed (%d): %s\n",
               (int)st, api.last_error());
        return 1;
    }
    for (fi = 0; fi < LENSTEXT_FIXTURE_COUNT; fi++) {
        const LenstextFixture* f = &lenstext_fixtures[fi];
        if (run_fixture(&api, eng, f, NULL)) {
            printf("PASS: %s reads \"%s\"\n", f->name,
                   f->expect ? f->expect : "");
        } else {
            printf("FAIL: %s did not read \"%s\"\n", f->name,
                   f->expect ? f->expect : "");
            failures++;
        }
    }
    api.destroy(eng);
    lenstext_unload(&api);
    printf(failures ? "PACKAGED: FAIL\n" : "PACKAGED: ALL PASS\n");
    return failures ? 1 : 0;
}

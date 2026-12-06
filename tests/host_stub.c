#include "lenstext.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#include <windows.h>
#else
#include <dlfcn.h>
#endif

typedef LenstextStatus (*create_fn)(const LenstextConfig*, LenstextEngine**);
typedef void (*destroy_fn)(LenstextEngine*);
typedef LenstextStatus (*ocr_rgba_fn)(LenstextEngine*, const uint8_t*, uint32_t,
                                      uint32_t, uint32_t, char**);
typedef LenstextStatus (*ocr_file_fn)(LenstextEngine*, const char*, char**);
typedef void (*free_string_fn)(char*);
typedef const char* (*last_error_fn)(void);
typedef const char* (*version_fn)(void);

static int failures = 0;

#define CHECK(cond, msg) do { \
    if (cond) { printf("PASS: %s\n", msg); } \
    else { printf("FAIL: %s\n", msg); failures++; } \
} while (0)

int main(int argc, char** argv)
{
    const char* lib = argc > 1 ? argv[1] : "lenstext";
    void* h;
    create_fn p_create;
    destroy_fn p_destroy;
    ocr_rgba_fn p_ocr_rgba;
    ocr_file_fn p_ocr_file;
    free_string_fn p_free_string;
    last_error_fn p_last_error;
    version_fn p_version;
    LenstextEngine* engine = NULL;
    LenstextConfig cfg;
    LenstextStatus st;
    char* json = NULL;
    uint8_t pixels[4 * 4 * 4];

#if defined(_WIN32)
    h = LoadLibraryA(lib);
    if (!h) { printf("FAIL: LoadLibraryA(%s)\n", lib); return 1; }
#define RESOLVE(field, symbol) p_##field = (field##_fn)GetProcAddress((HMODULE)h, #symbol); \
    if (!p_##field) { printf("FAIL: GetProcAddress(%s)\n", #symbol); return 1; }
#else
    h = dlopen(lib, RTLD_NOW);
    if (!h) { printf("FAIL: dlopen(%s): %s\n", lib, dlerror()); return 1; }
#define RESOLVE(field, symbol) p_##field = (field##_fn)dlsym(h, #symbol); \
    if (!p_##field) { printf("FAIL: dlsym(%s)\n", #symbol); return 1; }
#endif

    RESOLVE(create, lenstext_create)
    RESOLVE(destroy, lenstext_destroy)
    RESOLVE(ocr_rgba, lenstext_ocr_rgba)
    RESOLVE(ocr_file, lenstext_ocr_file)
    RESOLVE(free_string, lenstext_free_string)
    RESOLVE(last_error, lenstext_last_error)
    RESOLVE(version, lenstext_version)
#undef RESOLVE

    CHECK(p_version() && strlen(p_version()) > 0, "lenstext_version returns a string");
    printf("version: %s\n", p_version());

    memset(&cfg, 0, sizeof(cfg));
    cfg.struct_size = sizeof(cfg);
    cfg.language = "eng";
    cfg.enable_preprocessing = 1;

    st = p_create(&cfg, &engine);
    CHECK(st == LENSTEXT_OK && engine != NULL, "lenstext_create succeeds");

    st = p_create(NULL, NULL);
    CHECK(st == LENSTEXT_ERR_INVALID_ARG, "lenstext_create(NULL out) -> INVALID_ARG");
    CHECK(p_last_error() && strlen(p_last_error()) > 0, "last_error readable after failure");

    memset(pixels, 0xFF, sizeof(pixels));
    st = p_ocr_rgba(engine, pixels, 4, 4, 0, &json);
    CHECK(st == LENSTEXT_OK || st == LENSTEXT_ERR_UNSUPPORTED || st == LENSTEXT_ERR_OCR_FAILED,
          "ocr_rgba returns a status code, no crash");
    if (st == LENSTEXT_OK && json) {
        CHECK(json[0] == '{', "ocr_rgba JSON starts with '{'");
        p_free_string(json);
    }

    st = p_ocr_rgba(engine, NULL, 4, 4, 0, &json);
    CHECK(st == LENSTEXT_ERR_INVALID_ARG, "ocr_rgba(NULL pixels) -> INVALID_ARG");
    st = p_ocr_rgba(engine, pixels, 0, 4, 0, &json);
    CHECK(st == LENSTEXT_ERR_INVALID_ARG, "ocr_rgba(0 width) -> INVALID_ARG");
    st = p_ocr_rgba(engine, pixels, 4, 4, 8, &json);
    CHECK(st == LENSTEXT_ERR_INVALID_ARG, "ocr_rgba(stride < w*4) -> INVALID_ARG");

    st = p_ocr_file(engine, "", &json);
    CHECK(st == LENSTEXT_ERR_INVALID_ARG, "ocr_file(empty path) -> INVALID_ARG");

    p_free_string(NULL);
    CHECK(1, "free_string(NULL) is a safe no-op");

    p_destroy(engine);
    p_destroy(NULL);
    CHECK(1, "destroy(NULL) is a safe no-op");

    printf(failures ? "HOST STUB: %d FAILURES\n" : "HOST STUB: ALL PASS\n", failures);
    return failures ? 1 : 0;
}

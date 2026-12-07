#include "backend.h"
#include "lenstext.h"

#include <stdio.h>

static int stub_init(void** ctx, const char* model_dir, const char* language,
                     int thread_count, int enable_preprocessing, uint32_t flags)
{
    (void)model_dir;
    (void)language;
    (void)thread_count;
    (void)enable_preprocessing;
    (void)flags;
    *ctx = (void*)1;
    return LENSTEXT_OK;
}

static int stub_recognize_rgba(void* ctx, const uint8_t* rgba, uint32_t w, uint32_t h,
                               uint32_t stride, char** out_json)
{
    (void)ctx;
    (void)rgba;
    (void)w;
    (void)h;
    (void)stride;
    (void)out_json;
    return LENSTEXT_ERR_UNSUPPORTED;
}

static int stub_recognize_file(void* ctx, const char* image_path_utf8, char** out_json)
{
    (void)ctx;
    (void)image_path_utf8;
    (void)out_json;
    return LENSTEXT_ERR_UNSUPPORTED;
}

static void stub_destroy(void* ctx)
{
    (void)ctx;
}

const LenstextBackend lenstext_backend_stub = {
    "stub",
    stub_init,
    stub_recognize_rgba,
    stub_recognize_file,
    stub_destroy
};

#include "lenstext.h"
#include "backend.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>

#if defined(_WIN32)
#define LENSTEXT_TLS __declspec(thread)
#else
#define LENSTEXT_TLS _Thread_local
#endif

#define LENSTEXT_VERSION_STRING "1.0.0"
#define LENSTEXT_ERR_BUF 2048

extern const LenstextBackend lenstext_backend_stub;
#if defined(LENSTEXT_ENGINE_TESSERACT)
extern const LenstextBackend lenstext_backend_tesseract;
#endif

struct LenstextEngine {
    const LenstextBackend* backend;
    void* backend_ctx;
    char* language;
    char* model_dir;
    int enable_preprocessing;
    int thread_count;
    uint32_t flags;
};

static LENSTEXT_TLS char g_last_error[LENSTEXT_ERR_BUF];

void lenstext_set_error(const char* fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(g_last_error, LENSTEXT_ERR_BUF, fmt, ap);
    va_end(ap);
    g_last_error[LENSTEXT_ERR_BUF - 1] = '\0';
}

static void set_error(const char* fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(g_last_error, LENSTEXT_ERR_BUF, fmt, ap);
    va_end(ap);
    g_last_error[LENSTEXT_ERR_BUF - 1] = '\0';
}

static void clear_error(void)
{
    g_last_error[0] = '\0';
}

static char* dup_str(const char* s)
{
    size_t n;
    char* p;
    if (!s)
        return NULL;
    n = strlen(s) + 1;
    p = (char*)malloc(n);
    if (p)
        memcpy(p, s, n);
    return p;
}

const LenstextBackend* lenstext_backend_selected(void)
{
#if defined(LENSTEXT_ENGINE_TESSERACT)
    return &lenstext_backend_tesseract;
#else
    return &lenstext_backend_stub;
#endif
}

LENSTEXT_API LenstextStatus lenstext_create(
    const LenstextConfig* config,
    LenstextEngine** out_engine
)
{
    LenstextEngine* eng;
    const LenstextBackend* backend;
    int rc;
    clear_error();
    if (!out_engine) {
        set_error("lenstext_create: out_engine is NULL");
        return LENSTEXT_ERR_INVALID_ARG;
    }
    *out_engine = NULL;
    if (config && config->struct_size != 0 && config->struct_size < sizeof(uint32_t)) {
        set_error("lenstext_create: invalid struct_size %u", config->struct_size);
        return LENSTEXT_ERR_INVALID_ARG;
    }
    eng = (LenstextEngine*)calloc(1, sizeof(LenstextEngine));
    if (!eng) {
        set_error("lenstext_create: out of memory");
        return LENSTEXT_ERR_OUT_OF_MEMORY;
    }
    backend = lenstext_backend_selected();
    eng->backend = backend;
    eng->enable_preprocessing = config ? config->enable_preprocessing : 1;
    eng->thread_count = config ? config->thread_count : 0;
    /* flags was appended after 1.0; honour struct_size so a caller with an
       older, smaller struct is never read past the fields it filled in. */
    eng->flags = 0;
    if (config && config->struct_size >=
            offsetof(LenstextConfig, flags) + sizeof(config->flags))
        eng->flags = config->flags;
    eng->language = dup_str(config ? config->language : NULL);
    eng->model_dir = dup_str(config ? config->model_dir : NULL);
    if ((config && config->language && !eng->language) ||
        (config && config->model_dir && !eng->model_dir)) {
        lenstext_destroy(eng);
        set_error("lenstext_create: out of memory");
        return LENSTEXT_ERR_OUT_OF_MEMORY;
    }
    rc = backend->init(&eng->backend_ctx, eng->model_dir, eng->language,
                       eng->thread_count, eng->enable_preprocessing, eng->flags);
    if (rc != LENSTEXT_OK) {
        lenstext_destroy(eng);
        if (g_last_error[0] == '\0')
            set_error("lenstext_create: engine '%s' init failed (%d)", backend->name, rc);
        return (LenstextStatus)rc;
    }
    *out_engine = eng;
    return LENSTEXT_OK;
}

LENSTEXT_API void lenstext_destroy(LenstextEngine* engine)
{
    if (!engine)
        return;
    if (engine->backend && engine->backend->destroy)
        engine->backend->destroy(engine->backend_ctx);
    free(engine->language);
    free(engine->model_dir);
    free(engine);
}

static int validate_rgba_args(const uint8_t* rgba, uint32_t width, uint32_t height,
                              uint32_t stride_bytes, char** out_json)
{
    if (!out_json) {
        set_error("lenstext_ocr_rgba: out_json_utf8 is NULL");
        return LENSTEXT_ERR_INVALID_ARG;
    }
    *out_json = NULL;
    if (!rgba) {
        set_error("lenstext_ocr_rgba: rgba_pixels is NULL");
        return LENSTEXT_ERR_INVALID_ARG;
    }
    if (width == 0 || height == 0) {
        set_error("lenstext_ocr_rgba: width and height must be non-zero");
        return LENSTEXT_ERR_INVALID_ARG;
    }
    if (stride_bytes != 0 && stride_bytes < width * 4u) {
        set_error("lenstext_ocr_rgba: stride_bytes (%u) < width*4 (%u)",
                  stride_bytes, width * 4u);
        return LENSTEXT_ERR_INVALID_ARG;
    }
    if ((uint64_t)(stride_bytes ? stride_bytes : width * 4u) * height > (uint64_t)1 << 40) {
        set_error("lenstext_ocr_rgba: image dimensions too large");
        return LENSTEXT_ERR_INVALID_ARG;
    }
    return LENSTEXT_OK;
}

LENSTEXT_API LenstextStatus lenstext_ocr_rgba(
    LenstextEngine* engine,
    const uint8_t* rgba_pixels,
    uint32_t width,
    uint32_t height,
    uint32_t stride_bytes,
    char** out_json_utf8
)
{
    int rc;
    clear_error();
    if (!engine || !engine->backend) {
        set_error("lenstext_ocr_rgba: engine is NULL");
        if (out_json_utf8)
            *out_json_utf8 = NULL;
        return LENSTEXT_ERR_INVALID_ARG;
    }
    rc = validate_rgba_args(rgba_pixels, width, height, stride_bytes, out_json_utf8);
    if (rc != LENSTEXT_OK)
        return (LenstextStatus)rc;
    rc = engine->backend->recognize_rgba(engine->backend_ctx, rgba_pixels, width, height,
                                         stride_bytes ? stride_bytes : width * 4u,
                                         out_json_utf8);
    if (rc != LENSTEXT_OK && out_json_utf8)
        *out_json_utf8 = NULL;
    if (rc != LENSTEXT_OK && g_last_error[0] == '\0')
        set_error("lenstext_ocr_rgba: OCR failed (%d)", rc);
    return (LenstextStatus)rc;
}

LENSTEXT_API LenstextStatus lenstext_ocr_file(
    LenstextEngine* engine,
    const char* image_path_utf8,
    char** out_json_utf8
)
{
    int rc;
    clear_error();
    if (!engine || !engine->backend) {
        set_error("lenstext_ocr_file: engine is NULL");
        if (out_json_utf8)
            *out_json_utf8 = NULL;
        return LENSTEXT_ERR_INVALID_ARG;
    }
    if (!out_json_utf8) {
        set_error("lenstext_ocr_file: out_json_utf8 is NULL");
        return LENSTEXT_ERR_INVALID_ARG;
    }
    *out_json_utf8 = NULL;
    if (!image_path_utf8 || image_path_utf8[0] == '\0') {
        set_error("lenstext_ocr_file: image_path_utf8 is empty");
        return LENSTEXT_ERR_INVALID_ARG;
    }
    if (!engine->backend->recognize_file) {
        set_error("lenstext_ocr_file: not supported by engine '%s'", engine->backend->name);
        return LENSTEXT_ERR_UNSUPPORTED;
    }
    rc = engine->backend->recognize_file(engine->backend_ctx, image_path_utf8, out_json_utf8);
    if (rc != LENSTEXT_OK && out_json_utf8)
        *out_json_utf8 = NULL;
    if (rc != LENSTEXT_OK && g_last_error[0] == '\0')
        set_error("lenstext_ocr_file: OCR failed (%d)", rc);
    return (LenstextStatus)rc;
}

LENSTEXT_API void lenstext_free_string(char* str)
{
    free(str);
}

LENSTEXT_API const char* lenstext_last_error(void)
{
    return g_last_error;
}

LENSTEXT_API const char* lenstext_version(void)
{
    return LENSTEXT_VERSION_STRING;
}

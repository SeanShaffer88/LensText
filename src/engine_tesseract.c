#if !defined(_WIN32)
#define _POSIX_C_SOURCE 200809L
#endif

#include "backend.h"
#include "lenstext.h"
#include "preprocess.h"
#include "json_writer.h"

#include <tesseract/capi.h>
#include <leptonica/allheaders.h>

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#if defined(_WIN32)
#include <windows.h>
#else
#include <time.h>
#endif

typedef struct {
    TessBaseAPI* api;
    char* language;
    char* model_dir;
    int enable_preprocessing;
} TesseractCtx;

static long long now_ms(void)
{
#if defined(_WIN32)
    static LARGE_INTEGER freq = {0};
    LARGE_INTEGER now;
    if (freq.QuadPart == 0)
        QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&now);
    return (long long)(now.QuadPart * 1000 / freq.QuadPart);
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
#endif
}

static char* join_path(const char* dir, const char* file)
{
    size_t a, b;
    char* p;
    char sep;
    if (!dir || !*dir)
        return NULL;
    a = strlen(dir);
    b = strlen(file);
    sep = (dir[a - 1] == '/' || dir[a - 1] == '\\') ? '\0' : '/';
    p = (char*)malloc(a + (sep ? 1 : 0) + b + 1);
    if (!p)
        return NULL;
    memcpy(p, dir, a);
    if (sep)
        p[a++] = '/';
    memcpy(p + a, file, b + 1);
    return p;
}

static int file_exists(const char* path)
{
    FILE* f = fopen(path, "rb");
    if (f) {
        fclose(f);
        return 1;
    }
    return 0;
}

static const char* resolve_model_dir(const char* configured)
{
    const char* env;
    if (configured && *configured)
        return configured;
    env = getenv("LENSTEXT_MODEL_DIR");
    if (env && *env)
        return env;
    return "tessdata";
}

static int tess_init(void** ctx, const char* model_dir, const char* language,
                     int thread_count, int enable_preprocessing)
{
    TesseractCtx* c;
    const char* dir;
    const char* lang;
    char* model_file;
    TessBaseAPI* api;

    dir = resolve_model_dir(model_dir);
    lang = (language && *language) ? language : "eng";

    model_file = NULL;
    {
        size_t n = strlen(lang) + strlen(".traineddata") + 1;
        char* lang_file = (char*)malloc(n);
        if (!lang_file) {
            lenstext_set_error("tesseract: out of memory resolving model path");
            return LENSTEXT_ERR_OUT_OF_MEMORY;
        }
        snprintf(lang_file, n, "%s.traineddata", lang);
        model_file = join_path(dir, lang_file);
        free(lang_file);
    }
    if (!model_file) {
        lenstext_set_error("tesseract: out of memory resolving model path");
        return LENSTEXT_ERR_OUT_OF_MEMORY;
    }
    if (!file_exists(model_file)) {
        lenstext_set_error("tesseract: model file not found: %s",
                           model_file ? model_file : "<unresolved>");
        free(model_file);
        return LENSTEXT_ERR_MODEL_MISSING;
    }
    free(model_file);

    api = TessBaseAPICreate();
    if (!api) {
        lenstext_set_error("tesseract: TessBaseAPICreate failed");
        return LENSTEXT_ERR_ENGINE_INIT;
    }
    if (thread_count > 0)
        TessBaseAPISetVariable(api, "OMP_THREAD_LIMIT", "1");
    if (TessBaseAPIInit3(api, dir, lang) != 0) {
        lenstext_set_error("tesseract: TessBaseAPIInit3 failed for dir '%s' lang '%s'", dir, lang);
        TessBaseAPIDelete(api);
        return LENSTEXT_ERR_ENGINE_INIT;
    }

    c = (TesseractCtx*)calloc(1, sizeof(TesseractCtx));
    if (!c) {
        TessBaseAPIDelete(api);
        lenstext_set_error("tesseract: out of memory");
        return LENSTEXT_ERR_OUT_OF_MEMORY;
    }
    c->api = api;
    c->enable_preprocessing = enable_preprocessing;
    {
        size_t n = strlen(lang) + 1;
        c->language = (char*)malloc(n);
        n = strlen(dir) + 1;
        c->model_dir = (char*)malloc(n);
        if (!c->language || !c->model_dir) {
            free(c->language);
            free(c->model_dir);
            free(c);
            TessBaseAPIDelete(api);
            lenstext_set_error("tesseract: out of memory");
            return LENSTEXT_ERR_OUT_OF_MEMORY;
        }
        memcpy(c->language, lang, strlen(lang) + 1);
        memcpy(c->model_dir, dir, strlen(dir) + 1);
    }
    *ctx = c;
    return LENSTEXT_OK;
}

static char* build_json(TesseractCtx* c, const char* text,
                        uint32_t img_w, uint32_t img_h, long long elapsed)
{
    LenstextJsonWriter w;
    TessResultIterator* iter;
    int first = 1;

    lenstext_jw_init(&w);
    lenstext_jw_str(&w, "{\"version\":\"1.0\",\"text\":");
    lenstext_jw_cstr(&w, text ? text : "");
    lenstext_jw_str(&w, ",\"blocks\":[");

    iter = TessBaseAPIGetIterator(c->api);
    if (iter) {
        TessResultIteratorBegin(iter);
        {
            do {
                char* line = TessResultIteratorGetUTF8Text(iter, RIL_TEXTLINE);
                int x1 = 0, y1 = 0, x2 = 0, y2 = 0;
                float conf = TessResultIteratorConfidence(iter);
                if (!line)
                    continue;
                TessResultIteratorBoundingBox(iter, RIL_TEXTLINE, &x1, &y1, &x2, &y2);
                if (!first)
                    lenstext_jw_str(&w, ",");
                first = 0;
                lenstext_jw_str(&w, "{\"text\":");
                lenstext_jw_cstr(&w, line);
                lenstext_jw_str(&w, ",\"bbox\":{\"x\":");
                lenstext_jw_int(&w, x1);
                lenstext_jw_str(&w, ",\"y\":");
                lenstext_jw_int(&w, y1);
                lenstext_jw_str(&w, ",\"w\":");
                lenstext_jw_int(&w, x2 - x1);
                lenstext_jw_str(&w, ",\"h\":");
                lenstext_jw_int(&w, y2 - y1);
                lenstext_jw_str(&w, "},\"confidence\":");
                lenstext_jw_double(&w, conf);
                lenstext_jw_str(&w, ",\"level\":\"line\"}");
                TessDeleteText(line);
            } while (TessResultIteratorNext(iter, RIL_TEXTLINE));
        }
        TessResultIteratorDelete(iter);
    }

    lenstext_jw_str(&w, "],\"engine\":\"tesseract\",\"language\":");
    lenstext_jw_cstr(&w, c->language);
    lenstext_jw_str(&w, ",\"image\":{\"width\":");
    lenstext_jw_uint(&w, img_w);
    lenstext_jw_str(&w, ",\"height\":");
    lenstext_jw_uint(&w, img_h);
    lenstext_jw_str(&w, "},\"elapsed_ms\":");
    lenstext_jw_int(&w, elapsed);
    lenstext_jw_str(&w, "}");

    return lenstext_jw_steal(&w);
}

static int tess_recognize_rgba(void* ctx, const uint8_t* rgba, uint32_t w, uint32_t h,
                               uint32_t stride, char** out_json)
{
    TesseractCtx* c = (TesseractCtx*)ctx;
    LenstextGrayImage img = {0};
    char* text;
    long long t0, elapsed;
    int rc = LENSTEXT_OK;

    if (!lenstext_preprocess_rgba(rgba, w, h, stride, c->enable_preprocessing, &img)) {
        lenstext_set_error("tesseract: preprocessing failed (invalid input or OOM)");
        return LENSTEXT_ERR_INVALID_ARG;
    }
    t0 = now_ms();
    TessBaseAPISetImage(c->api, img.gray, (int)img.width, (int)img.height, 1, (int)img.width);
    if (TessBaseAPIRecognize(c->api, NULL) != 0) {
        lenstext_gray_free(&img);
        lenstext_set_error("tesseract: recognition failed");
        return LENSTEXT_ERR_OCR_FAILED;
    }
    text = TessBaseAPIGetUTF8Text(c->api);
    elapsed = now_ms() - t0;
    *out_json = build_json(c, text ? text : "", w, h, elapsed);
    TessDeleteText(text);
    lenstext_gray_free(&img);
    if (!*out_json) {
        lenstext_set_error("tesseract: out of memory building JSON");
        return LENSTEXT_ERR_OUT_OF_MEMORY;
    }
    return rc;
}

static int tess_recognize_file(void* ctx, const char* image_path_utf8, char** out_json)
{
    TesseractCtx* c = (TesseractCtx*)ctx;
    Pix* pix;
    char* text;
    long long t0, elapsed;

    pix = pixRead(image_path_utf8);
    if (!pix) {
        lenstext_set_error("tesseract: cannot read image file '%s'", image_path_utf8);
        return LENSTEXT_ERR_OCR_FAILED;
    }
    t0 = now_ms();
    TessBaseAPISetImage2(c->api, pix);
    if (TessBaseAPIRecognize(c->api, NULL) != 0) {
        pixDestroy(&pix);
        lenstext_set_error("tesseract: recognition failed for '%s'", image_path_utf8);
        return LENSTEXT_ERR_OCR_FAILED;
    }
    text = TessBaseAPIGetUTF8Text(c->api);
    elapsed = now_ms() - t0;
    *out_json = build_json(c, text ? text : "", (uint32_t)pixGetWidth(pix),
                           (uint32_t)pixGetHeight(pix), elapsed);
    TessDeleteText(text);
    pixDestroy(&pix);
    if (!*out_json) {
        lenstext_set_error("tesseract: out of memory building JSON");
        return LENSTEXT_ERR_OUT_OF_MEMORY;
    }
    return LENSTEXT_OK;
}

static void tess_destroy(void* ctx)
{
    TesseractCtx* c = (TesseractCtx*)ctx;
    if (!c)
        return;
    if (c->api)
        TessBaseAPIDelete(c->api);
    free(c->language);
    free(c->model_dir);
    free(c);
}

const LenstextBackend lenstext_backend_tesseract = {
    "tesseract",
    tess_init,
    tess_recognize_rgba,
    tess_recognize_file,
    tess_destroy
};

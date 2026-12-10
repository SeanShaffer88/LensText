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
/* Tesseract's capi.h, when compiled as C, does `#define BOOL int` (plus
   TRUE/FALSE) if BOOL is not already defined as a macro (capi.h in
   tesseract 5.5). windows.h must not be parsed with those macros live:
   minwindef.h's `typedef int BOOL;` would expand to `typedef int int;`,
   which MSVC rejects with C2632. The capi.h prototypes above were
   already declared with BOOL expanded to int, and nothing in this file
   uses BOOL/TRUE/FALSE, so dropping the macros here is safe. */
#undef BOOL
#undef TRUE
#undef FALSE
#include <windows.h>
#else
#include <time.h>
#include <unistd.h>
#endif

typedef struct {
    TessBaseAPI* api;
    char* language;
    char* model_dir;
    int enable_preprocessing;
    uint32_t flags;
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

/* Model discovery. Candidates are tried in order; the first directory
   that actually contains <language>.traineddata wins. The full list is
   reported in lenstext_last_error() when no candidate has the model. */
#define MAX_MODEL_CANDIDATES 8
#define MODEL_PATH_LEN 1024

static int add_candidate(char out[][MODEL_PATH_LEN], int n, const char* dir)
{
    if (!dir || !*dir || n >= MAX_MODEL_CANDIDATES)
        return n;
    snprintf(out[n], MODEL_PATH_LEN, "%s", dir);
    return n + 1;
}

static int collect_model_candidates(const char* configured,
                                    char out[][MODEL_PATH_LEN])
{
    int n = 0;
    const char* env;
    n = add_candidate(out, n, configured);
    env = getenv("LENSTEXT_TESSDATA_DIR");
    n = add_candidate(out, n, env);
    env = getenv("LENSTEXT_MODEL_DIR");
    n = add_candidate(out, n, env);
    n = add_candidate(out, n, "models/tessdata");
    n = add_candidate(out, n, "tessdata");
#if defined(_WIN32)
    {
        char exe[MODEL_PATH_LEN];
        DWORD len = GetModuleFileNameA(NULL, exe, sizeof(exe));
        if (len > 0 && len < sizeof(exe)) {
            char* slash = strrchr(exe, '\\');
            char adj[MODEL_PATH_LEN];
            if (slash) {
                *slash = '\0';
                snprintf(adj, sizeof(adj), "%s\\tessdata", exe);
                n = add_candidate(out, n, adj);
            }
        }
    }
#else
    {
        char exe[MODEL_PATH_LEN];
        ssize_t len = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
        if (len > 0) {
            char* slash;
            char adj[MODEL_PATH_LEN];
            exe[len] = '\0';
            slash = strrchr(exe, '/');
            if (slash) {
                *slash = '\0';
                snprintf(adj, sizeof(adj), "%s/tessdata", exe);
                n = add_candidate(out, n, adj);
            }
        }
    }
#endif
    return n;
}

static int tess_init(void** ctx, const char* model_dir, const char* language,
                     int thread_count, int enable_preprocessing, uint32_t flags)
{
    TesseractCtx* c;
    const char* lang;
    char candidates[MAX_MODEL_CANDIDATES][MODEL_PATH_LEN];
    int ncand, i, found = -1;
    char lang_file[64];
    TessBaseAPI* api;

    lang = (language && *language) ? language : "eng";
    if (strlen(lang) + strlen(".traineddata") >= sizeof(lang_file)) {
        /* snprintf would silently truncate the name and report a
           different file missing; fail with the real name instead. */
        lenstext_set_error("tesseract: language name too long: '%s'", lang);
        return LENSTEXT_ERR_MODEL_MISSING;
    }
    snprintf(lang_file, sizeof(lang_file), "%s.traineddata", lang);
    ncand = collect_model_candidates(model_dir, candidates);
    for (i = 0; i < ncand; i++) {
        char* path = join_path(candidates[i], lang_file);
        if (path && file_exists(path)) {
            found = i;
            free(path);
            break;
        }
        free(path);
    }
    if (found < 0) {
        char searched[MODEL_PATH_LEN * 2];
        size_t off = 0;
        searched[0] = '\0';
        for (i = 0; i < ncand && off < sizeof(searched); i++) {
            int w = snprintf(searched + off, sizeof(searched) - off,
                             "%s%s", i ? "; " : "", candidates[i]);
            if (w < 0)
                break;
            off += (size_t)w;
        }
        lenstext_set_error(
            "tesseract: model file '%s' not found; searched paths (in order): %s. "
            "Set LenstextConfig.model_dir or LENSTEXT_TESSDATA_DIR, or run scripts/get-tessdata.",
            lang_file, searched);
        return LENSTEXT_ERR_MODEL_MISSING;
    }

    /* Damaged-model check, before Tesseract sees the file: a real
       eng.traineddata is megabytes. A file that cannot be read, or one
       far too small to be a model, is corrupt or truncated. Report it
       in those words and name the file, so a damaged model never looks
       like a missing one (LENSTEXT_ERR_MODEL_MISSING above) or a vague
       engine failure. */
    {
        char* model_path = join_path(candidates[found], lang_file);
        FILE* mf = model_path ? fopen(model_path, "rb") : NULL;
        long model_size = -1;
        if (mf) {
            if (fseek(mf, 0, SEEK_END) == 0)
                model_size = ftell(mf);
            fclose(mf);
        }
        if (!mf || model_size < 4096) {
            lenstext_set_error(
                "tesseract: model file '%s' is corrupt or unreadable "
                "(%s). Replace it with a complete copy (run scripts/get-tessdata).",
                model_path ? model_path : lang_file,
                !mf ? "the file could not be opened for reading"
                    : "the file is truncated or too small to be a model");
            free(model_path);
            return LENSTEXT_ERR_ENGINE_INIT;
        }
        free(model_path);
    }

    api = TessBaseAPICreate();
    if (!api) {
        lenstext_set_error("tesseract: TessBaseAPICreate failed");
        return LENSTEXT_ERR_ENGINE_INIT;
    }
    if (thread_count > 0)
        TessBaseAPISetVariable(api, "OMP_THREAD_LIMIT", "1");
    if (TessBaseAPIInit3(api, candidates[found], lang) != 0) {
        char* model_path = join_path(candidates[found], lang_file);
        lenstext_set_error(
            "tesseract: model file '%s' is corrupt or unreadable "
            "(Tesseract rejected it during load). Replace it with a "
            "complete copy (run scripts/get-tessdata).",
            model_path ? model_path : lang_file);
        free(model_path);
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
    c->flags = flags;
    {
        size_t n = strlen(lang) + 1;
        c->language = (char*)malloc(n);
        n = strlen(candidates[found]) + 1;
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
        memcpy(c->model_dir, candidates[found], strlen(candidates[found]) + 1);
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
        /* capi.h: Begin/BoundingBox are PageIterator functions, not
           ResultIterator ones. The page iterator is obtained from the
           result iterator (it is the same underlying object in capi.cpp,
           so it must NOT be deleted separately). Confidence and
           GetUTF8Text are ResultIterator functions taking a level. */
        TessPageIterator* pi = TessResultIteratorGetPageIterator(iter);
        TessPageIteratorBegin(pi);
        {
            do {
                char* line = TessResultIteratorGetUTF8Text(iter, RIL_TEXTLINE);
                int x1 = 0, y1 = 0, x2 = 0, y2 = 0;
                float conf = TessResultIteratorConfidence(iter, RIL_TEXTLINE);
                if (!line)
                    continue;
                TessPageIteratorBoundingBox(pi, RIL_TEXTLINE, &x1, &y1, &x2, &y2);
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

    /* Opt-in word level (LENSTEXT_FLAG_INCLUDE_WORDS): an extra "words"
       array. The existing "blocks" (line level) schema is unchanged. */
    if (c->flags & LENSTEXT_FLAG_INCLUDE_WORDS) {
        TessResultIterator* witer;
        int wfirst = 1;
        lenstext_jw_str(&w, "],\"words\":[");
        witer = TessBaseAPIGetIterator(c->api);
        if (witer) {
            TessPageIterator* wpi = TessResultIteratorGetPageIterator(witer);
            TessPageIteratorBegin(wpi);
            do {
                char* word = TessResultIteratorGetUTF8Text(witer, RIL_WORD);
                int x1 = 0, y1 = 0, x2 = 0, y2 = 0;
                float wconf;
                if (!word)
                    continue;
                wconf = TessResultIteratorConfidence(witer, RIL_WORD);
                TessPageIteratorBoundingBox(wpi, RIL_WORD, &x1, &y1, &x2, &y2);
                if (!wfirst)
                    lenstext_jw_str(&w, ",");
                wfirst = 0;
                lenstext_jw_str(&w, "{\"text\":");
                lenstext_jw_cstr(&w, word);
                lenstext_jw_str(&w, ",\"bbox\":{\"x\":");
                lenstext_jw_int(&w, x1);
                lenstext_jw_str(&w, ",\"y\":");
                lenstext_jw_int(&w, y1);
                lenstext_jw_str(&w, ",\"w\":");
                lenstext_jw_int(&w, x2 - x1);
                lenstext_jw_str(&w, ",\"h\":");
                lenstext_jw_int(&w, y2 - y1);
                lenstext_jw_str(&w, "},\"confidence\":");
                lenstext_jw_double(&w, wconf);
                lenstext_jw_str(&w, ",\"level\":\"word\"}");
                TessDeleteText(word);
            } while (TessResultIteratorNext(witer, RIL_WORD));
            TessResultIteratorDelete(witer);
        }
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
    PIX* pix;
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

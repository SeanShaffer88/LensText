#ifndef LENSTEXT_H
#define LENSTEXT_H

#include <stdint.h>
#include <stddef.h>

#ifdef _WIN32
  #if defined(LENSTEXT_STATIC)
    #define LENSTEXT_API
  #elif defined(LENSTEXT_BUILD)
    #define LENSTEXT_API __declspec(dllexport)
  #else
    #define LENSTEXT_API __declspec(dllimport)
  #endif
#else
  #define LENSTEXT_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef struct LenstextEngine LenstextEngine;

typedef enum {
    LENSTEXT_OK = 0,
    LENSTEXT_ERR_INVALID_ARG = 1,
    LENSTEXT_ERR_OUT_OF_MEMORY = 2,
    LENSTEXT_ERR_ENGINE_INIT = 3,
    LENSTEXT_ERR_OCR_FAILED = 4,
    LENSTEXT_ERR_MODEL_MISSING = 5,
    LENSTEXT_ERR_UNSUPPORTED = 6
} LenstextStatus;

/* Opt-in output flags for LenstextConfig.flags (append-only, ABI-safe). */
#define LENSTEXT_FLAG_INCLUDE_WORDS 0x00000001u

typedef struct {
    uint32_t struct_size;
    const char* language;
    const char* model_dir;
    int32_t   enable_preprocessing;
    int32_t   thread_count;
    /* Appended after 1.0: only read when struct_size covers this field.
       Older callers that pass a smaller struct_size get the default (0). */
    uint32_t  flags;
} LenstextConfig;

LENSTEXT_API LenstextStatus lenstext_create(
    const LenstextConfig* config,
    LenstextEngine** out_engine
);

LENSTEXT_API void lenstext_destroy(LenstextEngine* engine);

LENSTEXT_API LenstextStatus lenstext_ocr_rgba(
    LenstextEngine* engine,
    const uint8_t* rgba_pixels,
    uint32_t width,
    uint32_t height,
    uint32_t stride_bytes,
    char** out_json_utf8
);

LENSTEXT_API LenstextStatus lenstext_ocr_file(
    LenstextEngine* engine,
    const char* image_path_utf8,
    char** out_json_utf8
);

LENSTEXT_API void lenstext_free_string(char* str);

LENSTEXT_API const char* lenstext_last_error(void);

LENSTEXT_API const char* lenstext_version(void);

#ifdef __cplusplus
}
#endif

#endif

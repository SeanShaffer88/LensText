#ifndef LENSTEXT_BACKEND_H
#define LENSTEXT_BACKEND_H

#include <stdint.h>

typedef struct {
    const char* name;
    int  (*init)(void** ctx, const char* model_dir, const char* language,
                 int thread_count, int enable_preprocessing, uint32_t flags);
    int  (*recognize_rgba)(void* ctx, const uint8_t* rgba,
                           uint32_t w, uint32_t h, uint32_t stride,
                           char** out_json);
    int  (*recognize_file)(void* ctx, const char* image_path_utf8,
                           char** out_json);
    void (*destroy)(void* ctx);
} LenstextBackend;

const LenstextBackend* lenstext_backend_selected(void);

void lenstext_set_error(const char* fmt, ...);

#endif

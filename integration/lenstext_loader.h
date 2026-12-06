#ifndef LENSTEXT_LOADER_H
#define LENSTEXT_LOADER_H

#include "lenstext.h"

#ifdef _WIN32
#include <windows.h>
#endif

typedef struct {
#if defined(_WIN32)
    HMODULE module;
#else
    void* module;
#endif
    LenstextStatus (*create)(const LenstextConfig*, LenstextEngine**);
    void (*destroy)(LenstextEngine*);
    LenstextStatus (*ocr_rgba)(LenstextEngine*, const uint8_t*, uint32_t,
                               uint32_t, uint32_t, char**);
    LenstextStatus (*ocr_file)(LenstextEngine*, const char*, char**);
    void (*free_string)(char*);
    const char* (*last_error)(void);
    const char* (*version)(void);
} LenstextApi;

int lenstext_load(LenstextApi* api, const char* dll_path);
void lenstext_unload(LenstextApi* api);

#endif

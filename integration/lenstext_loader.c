#include "lenstext_loader.h"

#include <string.h>

#if !defined(_WIN32)
#include <dlfcn.h>
#endif

int lenstext_load(LenstextApi* api, const char* dll_path)
{
    if (!api || !dll_path)
        return -1;
    memset(api, 0, sizeof(*api));
#if defined(_WIN32)
    api->module = LoadLibraryA(dll_path);
    if (!api->module)
        return -1;
#define LOAD(field, symbol) api->field = (void*)GetProcAddress(api->module, #symbol); \
    if (!api->field) { lenstext_unload(api); return -1; }
#else
    api->module = dlopen(dll_path, RTLD_NOW);
    if (!api->module)
        return -1;
#define LOAD(field, symbol) api->field = dlsym(api->module, #symbol); \
    if (!api->field) { lenstext_unload(api); return -1; }
#endif
    LOAD(create, lenstext_create)
    LOAD(destroy, lenstext_destroy)
    LOAD(ocr_rgba, lenstext_ocr_rgba)
    LOAD(ocr_file, lenstext_ocr_file)
    LOAD(free_string, lenstext_free_string)
    LOAD(last_error, lenstext_last_error)
    LOAD(version, lenstext_version)
#undef LOAD
    return 0;
}

void lenstext_unload(LenstextApi* api)
{
    if (!api || !api->module)
        return;
#if defined(_WIN32)
    FreeLibrary(api->module);
#else
    dlclose(api->module);
#endif
    api->module = 0;
}

#include "lenstext_loader.h"

#include <stdio.h>
#include <string.h>

static int extract_text_field(const char* json, char* out, size_t out_cap)
{
    const char* p = strstr(json, "\"text\":");
    size_t n = 0;
    if (!p)
        return -1;
    p += 7;
    if (*p != '"')
        return -1;
    p++;
    while (*p && *p != '"' && n + 1 < out_cap) {
        if (*p == '\\' && p[1]) {
            p++;
            switch (*p) {
            case 'n': out[n++] = '\n'; break;
            case 't': out[n++] = '\t'; break;
            case 'r': out[n++] = '\r'; break;
            default:  out[n++] = *p; break;
            }
            p++;
        } else {
            out[n++] = *p++;
        }
    }
    out[n] = '\0';
    return 0;
}

int run_ocr_on_region(LenstextApi* api, LenstextEngine* engine,
                      const uint8_t* cropped_rgba, uint32_t w, uint32_t h)
{
    char* json = NULL;
    char text[4096];
    LenstextStatus st = api->ocr_rgba(engine, cropped_rgba, w, h, w * 4, &json);
    if (st != LENSTEXT_OK) {
        fprintf(stderr, "OCR failed (%d): %s\n", st, api->last_error());
        return -1;
    }
    if (extract_text_field(json, text, sizeof(text)) == 0)
        printf("OCR text: %s\n", text);
    api->free_string(json);
    return 0;
}

int main(void)
{
    LenstextApi api;
    LenstextEngine* engine = NULL;
    LenstextConfig cfg;
    uint8_t fake_region[64 * 16 * 4];

    if (lenstext_load(&api, "lenstext.dll") != 0) {
        fprintf(stderr, "OCR component not installed (lenstext.dll missing)\n");
        return 1;
    }
    printf("lenstext version: %s\n", api.version());

    memset(&cfg, 0, sizeof(cfg));
    cfg.struct_size = sizeof(cfg);
    cfg.language = "eng";
    cfg.model_dir = "C:\\Program Files\\Snipit\\lenstext\\tessdata";
    cfg.enable_preprocessing = 1;
    if (api.create(&cfg, &engine) != LENSTEXT_OK) {
        fprintf(stderr, "engine init failed: %s\n", api.last_error());
        lenstext_unload(&api);
        return 1;
    }

    memset(fake_region, 0xFF, sizeof(fake_region));
    run_ocr_on_region(&api, engine, fake_region, 64, 16);

    api.destroy(engine);
    lenstext_unload(&api);
    return 0;
}

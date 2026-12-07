/* lenstext-cli: OCR one image file and print the text.
 *
 *   lenstext-cli [--json] [--lang eng] [--model-dir DIR] image.bmp|image.ppm
 *
 * Only dependency-free formats are supported: BMP (24/32-bit,
 * uncompressed) and PPM (P6 binary, P3 ASCII). The library itself takes
 * raw RGBA; this tool converts. Exit codes: 0 ok, 1 usage/io, 2 OCR error.
 */
#include "lenstext.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint16_t rd16(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static uint32_t rd32(const uint8_t* p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint8_t* read_file(const char* path, size_t* out_len)
{
    FILE* f = fopen(path, "rb");
    long n;
    uint8_t* buf;
    if (!f)
        return NULL;
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n <= 0) {
        fclose(f);
        return NULL;
    }
    buf = (uint8_t*)malloc((size_t)n);
    if (!buf || fread(buf, 1, (size_t)n, f) != (size_t)n) {
        free(buf);
        fclose(f);
        return NULL;
    }
    fclose(f);
    *out_len = (size_t)n;
    return buf;
}

static int load_bmp(const uint8_t* d, size_t len,
                    uint8_t** out, uint32_t* out_w, uint32_t* out_h)
{
    uint32_t data_off, dib, w, h, y;
    int32_t sw, sh;
    uint16_t bpp;
    int top_down;
    if (len < 54 || d[0] != 'B' || d[1] != 'M')
        return 0;
    data_off = rd32(d + 10);
    dib = rd32(d + 14);
    if (dib < 40)
        return 0;
    sw = (int32_t)rd32(d + 18);
    sh = (int32_t)rd32(d + 22);
    bpp = rd16(d + 28);
    if (sw <= 0 || sh == 0 || (bpp != 24 && bpp != 32) || rd32(d + 30) != 0)
        return 0;
    top_down = sh < 0;
    w = (uint32_t)sw;
    h = (uint32_t)(top_down ? -sh : sh);
    {
        uint32_t stride = ((w * (bpp / 8)) + 3u) & ~3u;
        uint8_t* rgba;
        if ((size_t)data_off + (size_t)stride * h > len)
            return 0;
        rgba = (uint8_t*)malloc((size_t)w * h * 4);
        if (!rgba)
            return 0;
        for (y = 0; y < h; y++) {
            uint32_t src_y = top_down ? y : (h - 1 - y);
            const uint8_t* row = d + data_off + (size_t)src_y * stride;
            uint32_t x;
            for (x = 0; x < w; x++) {
                const uint8_t* px = row + (size_t)x * (bpp / 8);
                uint8_t* dst = rgba + ((size_t)y * w + x) * 4;
                dst[0] = px[2];
                dst[1] = px[1];
                dst[2] = px[0];
                dst[3] = (bpp == 32) ? px[3] : 255;
            }
        }
        *out = rgba;
        *out_w = w;
        *out_h = h;
        return 1;
    }
}

static int next_token(const char** p, const char* end, char* tok, size_t cap)
{
    const char* s = *p;
    size_t n = 0;
    while (s < end && (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n')) {
        if (*s == '#') {
            while (s < end && *s != '\n')
                s++;
        } else {
            s++;
        }
    }
    while (s < end && *s != ' ' && *s != '\t' && *s != '\r' && *s != '\n' && n + 1 < cap)
        tok[n++] = *s++;
    tok[n] = '\0';
    *p = s;
    return n > 0;
}

static int load_ppm(const uint8_t* d, size_t len,
                    uint8_t** out, uint32_t* out_w, uint32_t* out_h)
{
    int binary;
    char tok[32];
    const char* p;
    const char* end = (const char*)d + len;
    uint32_t w, h, maxv, x, y;
    uint8_t* rgba;
    if (len < 3 || d[0] != 'P' || (d[1] != '6' && d[1] != '3'))
        return 0;
    binary = d[1] == '6';
    p = (const char*)d + 2;
    if (!next_token(&p, end, tok, sizeof(tok)))
        return 0;
    w = (uint32_t)strtoul(tok, NULL, 10);
    if (!next_token(&p, end, tok, sizeof(tok)))
        return 0;
    h = (uint32_t)strtoul(tok, NULL, 10);
    if (!next_token(&p, end, tok, sizeof(tok)))
        return 0;
    maxv = (uint32_t)strtoul(tok, NULL, 10);
    if (w == 0 || h == 0 || maxv == 0 || maxv > 255)
        return 0;
    rgba = (uint8_t*)malloc((size_t)w * h * 4);
    if (!rgba)
        return 0;
    if (binary) {
        p++; /* single whitespace after maxval */
        if ((size_t)(end - p) < (size_t)w * h * 3) {
            free(rgba);
            return 0;
        }
        for (y = 0; y < h; y++) {
            for (x = 0; x < w; x++) {
                const uint8_t* src = (const uint8_t*)p + ((size_t)y * w + x) * 3;
                uint8_t* dst = rgba + ((size_t)y * w + x) * 4;
                dst[0] = src[0];
                dst[1] = src[1];
                dst[2] = src[2];
                dst[3] = 255;
            }
        }
    } else {
        uint32_t i, n = w * h * 3;
        for (i = 0; i < n; i++) {
            if (!next_token(&p, end, tok, sizeof(tok))) {
                free(rgba);
                return 0;
            }
            rgba[(size_t)(i / 3) * 4 + (i % 3)] = (uint8_t)strtoul(tok, NULL, 10);
            if (i % 3 == 2)
                rgba[(size_t)(i / 3) * 4 + 3] = 255;
        }
    }
    *out = rgba;
    *out_w = w;
    *out_h = h;
    return 1;
}

/* Print the "text" field of the JSON, unescaping the common escapes. */
static void print_text_field(const char* json)
{
    const char* p = strstr(json, "\"text\":");
    if (!p)
        return;
    p = strchr(p + 7, '"');
    if (!p)
        return;
    p++;
    while (*p && *p != '"') {
        if (*p == '\\' && p[1]) {
            p++;
            switch (*p) {
            case 'n': putchar('\n'); break;
            case 't': putchar('\t'); break;
            case 'r': putchar('\r'); break;
            default: putchar(*p); break;
            }
            p++;
        } else {
            putchar(*p++);
        }
    }
}

int main(int argc, char** argv)
{
    const char* path = NULL;
    const char* lang = "eng";
    const char* model_dir = NULL;
    int want_json = 0;
    int i;
    uint8_t* file = NULL;
    uint8_t* rgba = NULL;
    uint32_t w = 0, h = 0;
    size_t len = 0;
    LenstextConfig cfg;
    LenstextEngine* eng = NULL;
    LenstextStatus st;
    char* json = NULL;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--json") == 0)
            want_json = 1;
        else if (strcmp(argv[i], "--lang") == 0 && i + 1 < argc)
            lang = argv[++i];
        else if (strcmp(argv[i], "--model-dir") == 0 && i + 1 < argc)
            model_dir = argv[++i];
        else if (argv[i][0] != '-')
            path = argv[i];
        else {
            fprintf(stderr, "lenstext-cli: unknown option %s\n", argv[i]);
            return 1;
        }
    }
    if (!path) {
        fprintf(stderr,
                "usage: lenstext-cli [--json] [--lang eng] [--model-dir DIR] "
                "image.bmp|image.ppm\n");
        return 1;
    }
    file = read_file(path, &len);
    if (!file) {
        fprintf(stderr, "lenstext-cli: cannot read %s\n", path);
        return 1;
    }
    if (!load_bmp(file, len, &rgba, &w, &h) && !load_ppm(file, len, &rgba, &w, &h)) {
        fprintf(stderr, "lenstext-cli: unsupported image (need BMP 24/32-bit or PPM P6/P3): %s\n", path);
        free(file);
        return 1;
    }
    free(file);

    memset(&cfg, 0, sizeof(cfg));
    cfg.struct_size = sizeof(cfg);
    cfg.language = lang;
    cfg.model_dir = model_dir;
    cfg.enable_preprocessing = 1;
    st = lenstext_create(&cfg, &eng);
    if (st != LENSTEXT_OK) {
        fprintf(stderr, "lenstext-cli: engine init failed (%d): %s\n",
                (int)st, lenstext_last_error());
        free(rgba);
        return 2;
    }
    st = lenstext_ocr_rgba(eng, rgba, w, h, w * 4, &json);
    free(rgba);
    if (st != LENSTEXT_OK) {
        fprintf(stderr, "lenstext-cli: OCR failed (%d): %s\n",
                (int)st, lenstext_last_error());
        lenstext_destroy(eng);
        return 2;
    }
    if (want_json)
        printf("%s\n", json);
    else
        print_text_field(json);
    lenstext_free_string(json);
    lenstext_destroy(eng);
    return 0;
}

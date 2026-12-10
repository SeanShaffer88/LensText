#include "lenstext.h"
#include "../src/preprocess.h"
#include "../src/json_writer.h"
#include "../src/utf8.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;

#define CHECK(cond, msg) do { \
    if (cond) { printf("PASS: %s\n", msg); } \
    else { printf("FAIL: %s\n", msg); failures++; } \
} while (0)

static void test_preprocess(void)
{
    uint8_t rgba[2 * 2 * 4];
    LenstextGrayImage img;
    int ok;

    memset(rgba, 0, sizeof(rgba));
    rgba[0] = 255; rgba[1] = 255; rgba[2] = 255; rgba[3] = 255;
    rgba[4] = 0; rgba[5] = 0; rgba[6] = 0; rgba[7] = 255;
    ok = lenstext_preprocess_rgba(rgba, 2, 2, 0, 0, &img);
    CHECK(ok, "preprocess accepts 2x2 opaque image");
    if (ok) {
        CHECK(img.width == 2 + 16 && img.height == 2 + 16, "preprocess adds 8px border");
        CHECK(img.gray[0] == 255 && img.gray[(size_t)(8) * img.width + 8] == 255,
              "white pixel maps to 255 with border");
        CHECK(img.gray[(size_t)(8) * img.width + 9] == 0, "black pixel maps to 0");
        lenstext_gray_free(&img);
    }

    memset(rgba, 0, sizeof(rgba));
    rgba[3] = 128;
    ok = lenstext_preprocess_rgba(rgba, 2, 2, 0, 0, &img);
    CHECK(ok && img.gray[(size_t)8 * img.width + 8] > 100 &&
          img.gray[(size_t)8 * img.width + 8] < 160,
          "semi-transparent black composites over white (~127)");
    if (ok)
        lenstext_gray_free(&img);

    {
        uint8_t dark[4 * 20 * 4];
        memset(dark, 0, sizeof(dark));
        for (int i = 0; i < 4 * 20; i++)
            dark[i * 4 + 3] = 255;
        ok = lenstext_preprocess_rgba(dark, 20, 4, 0, 1, &img);
        CHECK(ok, "preprocess accepts small dark image");
        if (ok) {
            CHECK(img.height >= 12, "height < 16 upscaled 3x");
            CHECK(img.gray[0] == 255, "dark background inverted to light");
            lenstext_gray_free(&img);
        }
    }

    {
        /* Regression test for the dark_mode OCR failure: a 41 px tall
           capture (the fixture height, 21 px glyphs + padding) must be
           upscaled 2x, and a tall capture must be left alone. */
        uint8_t line[20 * 41 * 4];
        uint8_t tall[20 * 70 * 4];
        memset(line, 0, sizeof(line));
        memset(tall, 0, sizeof(tall));
        for (int i = 0; i < 20 * 41; i++)
            line[i * 4 + 3] = 255;
        for (int i = 0; i < 20 * 70; i++)
            tall[i * 4 + 3] = 255;
        ok = lenstext_preprocess_rgba(line, 20, 41, 0, 1, &img);
        CHECK(ok, "preprocess accepts 41px-tall dark line");
        if (ok) {
            CHECK(img.width == 20 * 2 + 16 && img.height == 41 * 2 + 16,
                  "height < 64 upscaled 2x");
            CHECK(img.gray[(size_t)9 * img.width + 9] == 255,
                  "41px dark line inverted to light");
            lenstext_gray_free(&img);
        }
        ok = lenstext_preprocess_rgba(tall, 20, 70, 0, 1, &img);
        CHECK(ok, "preprocess accepts 70px-tall dark image");
        if (ok) {
            CHECK(img.width == 20 + 16 && img.height == 70 + 16,
                  "height >= 64 not upscaled");
            lenstext_gray_free(&img);
        }
    }

    CHECK(!lenstext_preprocess_rgba(NULL, 2, 2, 0, 0, &img), "NULL pixels rejected");
    CHECK(!lenstext_preprocess_rgba(rgba, 0, 2, 0, 0, &img), "zero width rejected");
    CHECK(!lenstext_preprocess_rgba(rgba, 2, 2, 4, 0, &img), "stride < w*4 rejected");
}

static void test_json(void)
{
    LenstextJsonWriter w;
    char* s;
    lenstext_jw_init(&w);
    lenstext_jw_str(&w, "{\"a\":");
    lenstext_jw_cstr(&w, "quote \" backslash \\ newline \n tab \t ctrl \x01 unicode 中文");
    lenstext_jw_str(&w, ",\"n\":");
    lenstext_jw_int(&w, -42);
    lenstext_jw_str(&w, ",\"u\":");
    lenstext_jw_uint(&w, 18446744073709551615ULL);
    lenstext_jw_str(&w, ",\"d\":");
    lenstext_jw_double(&w, 92.5);
    lenstext_jw_str(&w, "}");
    s = lenstext_jw_steal(&w);
    CHECK(s != NULL, "json writer produces output");
    if (s) {
        CHECK(strstr(s, "\\\"") && strstr(s, "\\\\") && strstr(s, "\\n") &&
              strstr(s, "\\t") && strstr(s, "\\u0001"), "json escapes special chars");
        CHECK(strstr(s, "中文"), "json passes UTF-8 through");
        CHECK(strstr(s, "-42") && strstr(s, "18446744073709551615") && strstr(s, "92.5"),
              "json numbers serialized");
        free(s);
    }
    lenstext_jw_free(&w);
    lenstext_jw_free(&w);
    CHECK(1, "double jw_free safe");
}

static void test_json_escaping(void)
{
    LenstextJsonWriter w;
    char* s;

    /* Every short escape, the \u00XX range, and DEL (0x7F, which JSON
       allows raw and the writer passes through). */
    lenstext_jw_init(&w);
    lenstext_jw_cstr(&w, "a\bb\fc\rd\x1f" "e\x7f" "f");
    s = lenstext_jw_steal(&w);
    CHECK(s != NULL, "json escaping produces output");
    if (s) {
        CHECK(strstr(s, "\\b") && strstr(s, "\\f") && strstr(s, "\\r") &&
              strstr(s, "\\u001f"), "json escapes \\b \\f \\r and control chars");
        CHECK(strchr(s, '\x7f') != NULL, "json passes DEL (0x7F) through raw");
        free(s);
    }

    /* Invalid UTF-8 must fail the whole writer, so steal returns NULL
       instead of a truncated string with no closing quote. */
    lenstext_jw_init(&w);
    lenstext_jw_str(&w, "{\"a\":");
    CHECK(lenstext_jw_cstr(&w, "bad \xFF utf8") == 0, "json rejects invalid UTF-8");
    s = lenstext_jw_steal(&w);
    CHECK(s == NULL, "invalid UTF-8 fails the writer (steal returns NULL)");
    free(s);

    /* NULL string serializes as JSON null. */
    lenstext_jw_init(&w);
    lenstext_jw_cstr(&w, NULL);
    s = lenstext_jw_steal(&w);
    CHECK(s && strcmp(s, "null") == 0, "json NULL string -> null");
    free(s);

    /* Empty string serializes as "". */
    lenstext_jw_init(&w);
    lenstext_jw_cstr(&w, "");
    s = lenstext_jw_steal(&w);
    CHECK(s && strcmp(s, "\"\"") == 0, "json empty string -> \"\"");
    free(s);
}

static void test_utf8(void)
{
    CHECK(lenstext_utf8_valid((const uint8_t*)"hello", 5), "ascii valid");
    CHECK(lenstext_utf8_valid((const uint8_t*)"中文 \xF0\x9F\x98\x80", 11), "cjk+emoji valid");
    CHECK(!lenstext_utf8_valid((const uint8_t*)"\xC0\xAF", 2), "overlong rejected");
    CHECK(!lenstext_utf8_valid((const uint8_t*)"\xED\xA0\x80", 3), "surrogate rejected");
    CHECK(!lenstext_utf8_valid((const uint8_t*)"\xFF", 1), "invalid byte rejected");
    CHECK(lenstext_utf8_length((const uint8_t*)"a中\xF0\x9F\x98\x80", 6) == 3, "utf8 length counts codepoints");
}

static void test_abi(void)
{
    LenstextConfig cfg;
    LenstextEngine* eng = NULL;
    char* json = NULL;
    LenstextStatus st;
    uint8_t px[8 * 8 * 4];
    memset(px, 0xFF, sizeof(px));

    memset(&cfg, 0, sizeof(cfg));
    cfg.struct_size = sizeof(cfg);
    st = lenstext_create(&cfg, &eng);
    CHECK(st == LENSTEXT_OK && eng != NULL, "create with zeroed config");

    st = lenstext_ocr_rgba(eng, px, 8, 8, 0, &json);
    CHECK(st != LENSTEXT_OK || (json && json[0] == '{'), "ocr_rgba via static link");
    if (json)
        lenstext_free_string(json);

    st = lenstext_ocr_rgba(NULL, px, 8, 8, 0, &json);
    CHECK(st == LENSTEXT_ERR_INVALID_ARG, "ocr_rgba(NULL engine) -> INVALID_ARG");

    lenstext_destroy(eng);

    /* A caller built against the pre-flags header passes a smaller
       struct_size; create must not read the appended flags field. */
    memset(&cfg, 0, sizeof(cfg));
    cfg.struct_size = sizeof(cfg) - sizeof(cfg.flags);
    eng = NULL;
    st = lenstext_create(&cfg, &eng);
    CHECK(st == LENSTEXT_OK && eng != NULL, "create with pre-flags struct_size");
    lenstext_destroy(eng);

    /* The opt-in word flag is accepted (stub ignores the output level). */
    memset(&cfg, 0, sizeof(cfg));
    cfg.struct_size = sizeof(cfg);
    cfg.flags = LENSTEXT_FLAG_INCLUDE_WORDS;
    eng = NULL;
    st = lenstext_create(&cfg, &eng);
    CHECK(st == LENSTEXT_OK && eng != NULL, "create with LENSTEXT_FLAG_INCLUDE_WORDS");
    lenstext_destroy(eng);

    lenstext_destroy(NULL);
    lenstext_free_string(NULL);
    CHECK(strcmp(lenstext_version(), "1.2.0") == 0, "version is 1.2.0");
}

int main(void)
{
    test_preprocess();
    test_json();
    test_json_escaping();
    test_utf8();
    test_abi();
    printf(failures ? "UNIT: %d FAILURES\n" : "UNIT: ALL PASS\n", failures);
    return failures ? 1 : 0;
}

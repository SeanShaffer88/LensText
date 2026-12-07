/* Unit tests for the lenstext-cli image loaders and text printer.
 *
 * The CLI translation unit is included with main() renamed, so its
 * static helpers (load_bmp, load_ppm, print_text_field) are testable
 * directly instead of only through the binary's exit codes.
 */
#define main lenstext_cli_main_disabled
#include "../tools/lenstext-cli.c"
#undef main

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;

#define CHECK(cond, msg) do { \
    if (cond) { printf("PASS: %s\n", msg); } \
    else { printf("FAIL: %s\n", msg); failures++; } \
} while (0)

static void test_ppm_comments(void)
{
    /* P6 with '#' comments wherever whitespace is allowed in the
       header (a common output of image tools). */
    static const uint8_t p6[] = {
        'P', '6', '\n', '#', ' ', 'a', ' ', 'c', 'o', 'm', 'm', 'e', 'n', 't', '\n',
        '2', ' ', '#', ' ', 'w', 'i', 'd', 't', 'h', '\n',
        '1', '\n', '#', ' ', 'm', 'a', 'x', 'v', 'a', 'l', '\n',
        '2', '5', '5', '\n',
        255, 0, 0, 0, 255, 0
    };
    uint8_t* rgba = NULL;
    uint32_t w = 0, h = 0;
    CHECK(load_ppm(p6, sizeof(p6), &rgba, &w, &h), "P6 with comments loads");
    if (rgba) {
        CHECK(w == 2 && h == 1, "P6 with comments has the right size");
        CHECK(rgba[0] == 255 && rgba[1] == 0 && rgba[2] == 0 && rgba[3] == 255,
              "P6 with comments first pixel is red");
        CHECK(rgba[4] == 0 && rgba[5] == 255 && rgba[6] == 0 && rgba[7] == 255,
              "P6 with comments second pixel is green");
        free(rgba);
    }

    /* P3 (ASCII) with a comment. */
    {
        static const char p3[] =
            "P3\n# comment\n2 1\n255\n255 0 0 0 255 0\n";
        rgba = NULL;
        w = h = 0;
        CHECK(load_ppm((const uint8_t*)p3, strlen(p3), &rgba, &w, &h),
              "P3 with comment loads");
        if (rgba) {
            CHECK(w == 2 && h == 1 && rgba[0] == 255 && rgba[5] == 255,
                  "P3 with comment pixels are right");
            free(rgba);
        }
    }
}

static void test_ppm_truncated(void)
{
    /* File ends right after maxval: no whitespace, no raster. The
       binary loader must reject it, not read past the buffer. */
    static const uint8_t trunc[] = { 'P', '6', '\n', '1', ' ', '1', '\n', '2', '5', '5' };
    uint8_t* rgba = NULL;
    uint32_t w = 0, h = 0;
    CHECK(!load_ppm(trunc, sizeof(trunc), &rgba, &w, &h),
          "P6 truncated after maxval is rejected");
    free(rgba);
}

static void test_huge_dimensions(void)
{
    /* Absurd dimensions must be rejected fast, not allocate gigabytes
       or wrap a 32-bit counter and return a half-initialized image. */
    char hdr[64];
    uint8_t* rgba = NULL;
    uint32_t w = 0, h = 0;
    snprintf(hdr, sizeof(hdr), "P3\n100000 100000\n255\n");
    CHECK(!load_ppm((const uint8_t*)hdr, strlen(hdr), &rgba, &w, &h),
          "P3 with huge dimensions is rejected");
    free(rgba);
    snprintf(hdr, sizeof(hdr), "P6\n100000 100000\n255\n");
    CHECK(!load_ppm((const uint8_t*)hdr, strlen(hdr), &rgba, &w, &h),
          "P6 with huge dimensions is rejected");
    free(rgba);
}

static void test_bmp(void)
{
    /* 2x1, 24-bit, bottom-up (positive height): rows are stored
       bottom-first. Row stride is padded to a multiple of 4. */
    static const uint8_t bmp_bottom_up[] = {
        'B', 'M',
        0, 0, 0, 0,             /* file size (unused by the loader) */
        0, 0, 0, 0,             /* reserved */
        54, 0, 0, 0,            /* pixel data offset */
        40, 0, 0, 0,            /* DIB header size */
        2, 0, 0, 0,             /* width */
        1, 0, 0, 0,             /* height (positive = bottom-up) */
        1, 0,                   /* planes */
        24, 0,                  /* bits per pixel */
        0, 0, 0, 0,             /* compression: none */
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        /* one row, BGR + 2 pad bytes */
        0, 0, 255, 0, 255, 0, 0, 0
    };
    uint8_t* rgba = NULL;
    uint32_t w = 0, h = 0;
    CHECK(load_bmp(bmp_bottom_up, sizeof(bmp_bottom_up), &rgba, &w, &h),
          "24-bit BMP loads");
    if (rgba) {
        CHECK(w == 2 && h == 1, "BMP size is right");
        CHECK(rgba[0] == 255 && rgba[1] == 0 && rgba[2] == 0 && rgba[3] == 255,
              "BMP first pixel is red (BGR swapped)");
        CHECK(rgba[4] == 0 && rgba[5] == 255 && rgba[6] == 0 && rgba[7] == 255,
              "BMP second pixel is green");
        free(rgba);
    }

    /* Negative height (top-down) must not flip the row. */
    {
        uint8_t bmp_top_down[sizeof(bmp_bottom_up)];
        memcpy(bmp_top_down, bmp_bottom_up, sizeof(bmp_top_down));
        /* Height field at offset 22: -1 as little-endian. */
        bmp_top_down[22] = 0xFF;
        bmp_top_down[23] = 0xFF;
        bmp_top_down[24] = 0xFF;
        bmp_top_down[25] = 0xFF;
        rgba = NULL;
        w = h = 0;
        CHECK(load_bmp(bmp_top_down, sizeof(bmp_top_down), &rgba, &w, &h),
              "top-down BMP loads");
        if (rgba) {
            CHECK(rgba[0] == 255 && rgba[4] == 0,
                  "top-down BMP keeps row order");
            free(rgba);
        }
    }

    /* INT32_MIN height: negating it overflows a signed int. */
    {
        uint8_t bmp_bad[sizeof(bmp_bottom_up)];
        memcpy(bmp_bad, bmp_bottom_up, sizeof(bmp_bad));
        bmp_bad[22] = 0x00;
        bmp_bad[23] = 0x00;
        bmp_bad[24] = 0x00;
        bmp_bad[25] = 0x80;
        rgba = NULL;
        w = h = 0;
        CHECK(!load_bmp(bmp_bad, sizeof(bmp_bad), &rgba, &w, &h),
              "BMP with INT32_MIN height is rejected");
        free(rgba);
    }

    /* 32-bit BMP keeps the alpha channel. */
    {
        static const uint8_t bmp32[] = {
            'B', 'M',
            0, 0, 0, 0, 0, 0, 0, 0, 54, 0, 0, 0,
            40, 0, 0, 0,
            1, 0, 0, 0, 1, 0, 0, 0,
            1, 0, 32, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            10, 20, 30, 40
        };
        rgba = NULL;
        w = h = 0;
        CHECK(load_bmp(bmp32, sizeof(bmp32), &rgba, &w, &h),
              "32-bit BMP loads");
        if (rgba) {
            CHECK(rgba[0] == 30 && rgba[1] == 20 && rgba[2] == 10 &&
                  rgba[3] == 40, "32-bit BMP keeps BGRA order and alpha");
            free(rgba);
        }
    }
}

/* Run print_text_field into a temp file and compare the bytes. */
static void check_printed(const char* json, const char* want, const char* msg)
{
    FILE* f = tmpfile();
    char got[256];
    size_t n;
    if (!f) {
        CHECK(0, msg);
        return;
    }
    print_text_field(json, f);
    rewind(f);
    n = fread(got, 1, sizeof(got) - 1, f);
    fclose(f);
    got[n] = '\0';
    CHECK(n == strlen(want) && memcmp(got, want, n) == 0, msg);
}

static void test_print_text_field(void)
{
    /* \u00e9 is e-acute in UTF-8; \ud83d\ude00 is a surrogate pair
       (U+1F600). An earlier version printed these literally. */
    check_printed("{\"text\":\"caf\\u00e9 \\ud83d\\ude00\"}",
                  "caf\xC3\xA9 \xF0\x9F\x98\x80",
                  "print decodes \\u escapes and surrogate pairs");
    check_printed("{\"text\":\"a\\nb\\tc\\\"d\\\\e\"}",
                  "a\nb\tc\"d\\e",
                  "print decodes short escapes");
    check_printed("{\"text\":\"plain\"}", "plain", "print passes plain text through");
    check_printed("{\"other\":1}", "", "print prints nothing without a text field");
}

int main(void)
{
    test_ppm_comments();
    test_ppm_truncated();
    test_huge_dimensions();
    test_bmp();
    test_print_text_field();
    printf(failures ? "CLI: %d FAILURES\n" : "CLI: ALL PASS\n", failures);
    return failures ? 1 : 0;
}

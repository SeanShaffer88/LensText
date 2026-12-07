#include "preprocess.h"

#include <stdlib.h>
#include <string.h>

#define LENSTEXT_PAD 8

static int checked_size(uint32_t w, uint32_t h, size_t* out)
{
    if (w == 0 || h == 0)
        return 0;
    if (w > (uint32_t)-1 / h)
        return 0;
    if ((uint64_t)w * h > ((uint64_t)-1) / sizeof(uint8_t))
        return 0;
    *out = (size_t)w * (size_t)h;
    return 1;
}

static uint8_t composite_channel(uint8_t fg, uint8_t alpha)
{
    return (uint8_t)((fg * alpha + 255 * (255 - alpha) + 127) / 255);
}

static int to_gray(const uint8_t* rgba, uint32_t w, uint32_t h, uint32_t stride,
                   uint8_t* gray)
{
    uint32_t x, y;
    for (y = 0; y < h; y++) {
        const uint8_t* row = rgba + (size_t)y * stride;
        uint8_t* dst = gray + (size_t)y * w;
        for (x = 0; x < w; x++) {
            const uint8_t* px = row + (size_t)x * 4;
            uint8_t r, g, b;
            if (px[3] == 255) {
                r = px[0];
                g = px[1];
                b = px[2];
            } else if (px[3] == 0) {
                r = g = b = 255;
            } else {
                r = composite_channel(px[0], px[3]);
                g = composite_channel(px[1], px[3]);
                b = composite_channel(px[2], px[3]);
            }
            dst[x] = (uint8_t)((299 * r + 587 * g + 114 * b + 500) / 1000);
        }
    }
    return 1;
}

static double mean_luminance(const uint8_t* gray, uint32_t w, uint32_t h)
{
    uint64_t sum = 0;
    size_t n = (size_t)w * h;
    size_t i;
    for (i = 0; i < n; i++)
        sum += gray[i];
    return n ? (double)sum / (double)n : 255.0;
}

static int upscale_bilinear(const uint8_t* src, uint32_t w, uint32_t h, uint32_t factor,
                            uint8_t** out, uint32_t* ow, uint32_t* oh)
{
    uint32_t nw, nh;
    uint8_t* dst;
    uint32_t x, y;
    if (w > (uint32_t)-1 / factor || h > (uint32_t)-1 / factor)
        return 0;
    nw = w * factor;
    nh = h * factor;
    {
        size_t sz;
        if (!checked_size(nw, nh, &sz))
            return 0;
        dst = (uint8_t*)malloc(sz);
        if (!dst)
            return 0;
    }
    for (y = 0; y < nh; y++) {
        double fy = ((double)y + 0.5) / factor - 0.5;
        uint32_t y0, y1;
        double wy;
        if (fy < 0) fy = 0;
        if (fy > (double)(h - 1)) fy = (double)(h - 1);
        y0 = (uint32_t)fy;
        y1 = (y0 + 1 < h) ? y0 + 1 : y0;
        wy = fy - (double)y0;
        for (x = 0; x < nw; x++) {
            double fx = ((double)x + 0.5) / factor - 0.5;
            uint32_t x0, x1;
            double wx;
            double v;
            if (fx < 0) fx = 0;
            if (fx > (double)(w - 1)) fx = (double)(w - 1);
            x0 = (uint32_t)fx;
            x1 = (x0 + 1 < w) ? x0 + 1 : x0;
            wx = fx - (double)x0;
            v = (1.0 - wy) * ((1.0 - wx) * src[(size_t)y0 * w + x0] + wx * src[(size_t)y0 * w + x1]) +
                wy * ((1.0 - wx) * src[(size_t)y1 * w + x0] + wx * src[(size_t)y1 * w + x1]);
            dst[(size_t)y * nw + x] = (uint8_t)(v + 0.5);
        }
    }
    *out = dst;
    *ow = nw;
    *oh = nh;
    return 1;
}

static int add_border(const uint8_t* src, uint32_t w, uint32_t h, uint32_t pad,
                      uint8_t** out, uint32_t* ow, uint32_t* oh)
{
    uint32_t nw, nh;
    uint8_t* dst;
    uint32_t x, y;
    if (w > (uint32_t)-1 - 2 * pad || h > (uint32_t)-1 - 2 * pad)
        return 0;
    nw = w + 2 * pad;
    nh = h + 2 * pad;
    {
        size_t sz;
        if (!checked_size(nw, nh, &sz))
            return 0;
        dst = (uint8_t*)malloc(sz);
        if (!dst)
            return 0;
    }
    memset(dst, 255, (size_t)nw * nh);
    for (y = 0; y < h; y++)
        memcpy(dst + (size_t)(y + pad) * nw + pad, src + (size_t)y * w, w);
    (void)x;
    *out = dst;
    *ow = nw;
    *oh = nh;
    return 1;
}

int lenstext_preprocess_rgba(
    const uint8_t* rgba,
    uint32_t width,
    uint32_t height,
    uint32_t stride_bytes,
    int enable_preprocessing,
    LenstextGrayImage* out
)
{
    uint8_t* gray = NULL;
    uint32_t gw, gh;
    size_t sz;
    if (!rgba || !out || width == 0 || height == 0)
        return 0;
    if (stride_bytes == 0)
        stride_bytes = width * 4;
    if (stride_bytes < width * 4)
        return 0;
    if ((uint64_t)stride_bytes * height > (uint64_t)-1)
        return 0;
    if (!checked_size(width, height, &sz))
        return 0;
    gray = (uint8_t*)malloc(sz);
    if (!gray)
        return 0;
    if (!to_gray(rgba, width, height, stride_bytes, gray)) {
        free(gray);
        return 0;
    }
    gw = width;
    gh = height;
    if (enable_preprocessing) {
        double mean = mean_luminance(gray, gw, gh);
        uint32_t i;
        if (mean < 128.0) {
            for (i = 0; i < gw * gh; i++)
                gray[i] = (uint8_t)(255 - gray[i]);
        }
        /* Upscale small captures: Tesseract's LSTM is unreliable on
           ~20 px glyphs. A 41 px tall dark-mode capture (21 px glyphs)
           read "OPEN" as "OPEM" while the same text on a light
           background barely passed; a 2x bilinear upscale (glyphs to
           ~42 px) reads both correctly at every page-segmentation
           mode. Heights are the padded capture height, so the 2x tier
           extends to < 64 to cover typical single-line UI captures. */
        if (gh < 16) {
            uint8_t* up = NULL;
            uint32_t uw, uh;
            if (upscale_bilinear(gray, gw, gh, 3, &up, &uw, &uh)) {
                free(gray);
                gray = up;
                gw = uw;
                gh = uh;
            }
        } else if (gh < 64) {
            uint8_t* up = NULL;
            uint32_t uw, uh;
            if (upscale_bilinear(gray, gw, gh, 2, &up, &uw, &uh)) {
                free(gray);
                gray = up;
                gw = uw;
                gh = uh;
            }
        }
    }
    {
        uint8_t* padded = NULL;
        uint32_t pw, ph;
        if (add_border(gray, gw, gh, LENSTEXT_PAD, &padded, &pw, &ph)) {
            free(gray);
            gray = padded;
            gw = pw;
            gh = ph;
        }
    }
    out->gray = gray;
    out->width = gw;
    out->height = gh;
    return 1;
}

void lenstext_gray_free(LenstextGrayImage* img)
{
    if (!img)
        return;
    free(img->gray);
    img->gray = NULL;
    img->width = 0;
    img->height = 0;
}

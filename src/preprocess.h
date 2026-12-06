#ifndef LENSTEXT_PREPROCESS_H
#define LENSTEXT_PREPROCESS_H

#include <stdint.h>
#include <stddef.h>

typedef struct {
    uint8_t* gray;
    uint32_t width;
    uint32_t height;
} LenstextGrayImage;

int lenstext_preprocess_rgba(
    const uint8_t* rgba,
    uint32_t width,
    uint32_t height,
    uint32_t stride_bytes,
    int enable_preprocessing,
    LenstextGrayImage* out
);

void lenstext_gray_free(LenstextGrayImage* img);

#endif

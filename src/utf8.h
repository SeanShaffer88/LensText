#ifndef LENSTEXT_UTF8_H
#define LENSTEXT_UTF8_H

#include <stdint.h>
#include <stddef.h>

int lenstext_utf8_valid(const uint8_t* s, size_t len);

size_t lenstext_utf8_length(const uint8_t* s, size_t len);

#endif

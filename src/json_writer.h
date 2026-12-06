#ifndef LENSTEXT_JSON_WRITER_H
#define LENSTEXT_JSON_WRITER_H

#include <stdint.h>
#include <stddef.h>

typedef struct {
    char* data;
    size_t len;
    size_t cap;
    int failed;
} LenstextJsonWriter;

void lenstext_jw_init(LenstextJsonWriter* w);

int  lenstext_jw_raw(LenstextJsonWriter* w, const char* s, size_t len);
int  lenstext_jw_str(LenstextJsonWriter* w, const char* s);
int  lenstext_jw_cstr(LenstextJsonWriter* w, const char* s);
int  lenstext_jw_uint(LenstextJsonWriter* w, uint64_t v);
int  lenstext_jw_int(LenstextJsonWriter* w, int64_t v);
int  lenstext_jw_double(LenstextJsonWriter* w, double v);
char* lenstext_jw_steal(LenstextJsonWriter* w);
void lenstext_jw_free(LenstextJsonWriter* w);

#endif

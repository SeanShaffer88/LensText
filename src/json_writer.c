#include "json_writer.h"
#include "utf8.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

static int jw_reserve(LenstextJsonWriter* w, size_t extra)
{
    size_t need;
    char* p;
    if (w->failed)
        return 0;
    need = w->len + extra + 1;
    if (need <= w->cap)
        return 1;
    {
        size_t newcap = w->cap ? w->cap : 256;
        while (newcap < need) {
            if (newcap > (size_t)-1 / 2) {
                w->failed = 1;
                return 0;
            }
            newcap *= 2;
        }
        p = (char*)realloc(w->data, newcap);
        if (!p) {
            w->failed = 1;
            return 0;
        }
        w->data = p;
        w->cap = newcap;
    }
    return 1;
}

void lenstext_jw_init(LenstextJsonWriter* w)
{
    w->data = NULL;
    w->len = 0;
    w->cap = 0;
    w->failed = 0;
}

int lenstext_jw_raw(LenstextJsonWriter* w, const char* s, size_t len)
{
    if (!jw_reserve(w, len))
        return 0;
    memcpy(w->data + w->len, s, len);
    w->len += len;
    w->data[w->len] = '\0';
    return 1;
}

int lenstext_jw_str(LenstextJsonWriter* w, const char* s)
{
    return lenstext_jw_raw(w, s, strlen(s));
}

int lenstext_jw_cstr(LenstextJsonWriter* w, const char* s)
{
    static const char hex[] = "0123456789abcdef";
    size_t i;
    size_t len;
    if (!s)
        return lenstext_jw_raw(w, "null", 4);
    len = strlen(s);
    if (!lenstext_utf8_valid((const uint8_t*)s, len)) {
        /* Mark the whole writer failed: otherwise lenstext_jw_steal would
           hand back a truncated string with no closing quote. */
        w->failed = 1;
        return 0;
    }
    if (!lenstext_jw_raw(w, "\"", 1))
        return 0;
    for (i = 0; i < len; i++) {
        unsigned char c = (unsigned char)s[i];
        switch (c) {
        case '"':
            if (!lenstext_jw_raw(w, "\\\"", 2)) return 0;
            break;
        case '\\':
            if (!lenstext_jw_raw(w, "\\\\", 2)) return 0;
            break;
        case '\b':
            if (!lenstext_jw_raw(w, "\\b", 2)) return 0;
            break;
        case '\f':
            if (!lenstext_jw_raw(w, "\\f", 2)) return 0;
            break;
        case '\n':
            if (!lenstext_jw_raw(w, "\\n", 2)) return 0;
            break;
        case '\r':
            if (!lenstext_jw_raw(w, "\\r", 2)) return 0;
            break;
        case '\t':
            if (!lenstext_jw_raw(w, "\\t", 2)) return 0;
            break;
        default:
            if (c < 0x20) {
                char esc[7];
                esc[0] = '\\';
                esc[1] = 'u';
                esc[2] = '0';
                esc[3] = '0';
                esc[4] = hex[(c >> 4) & 0xF];
                esc[5] = hex[c & 0xF];
                esc[6] = '\0';
                if (!lenstext_jw_raw(w, esc, 6)) return 0;
            } else {
                if (!lenstext_jw_raw(w, (const char*)&s[i], 1)) return 0;
            }
            break;
        }
    }
    return lenstext_jw_raw(w, "\"", 1);
}

int lenstext_jw_uint(LenstextJsonWriter* w, uint64_t v)
{
    char buf[24];
    int n = snprintf(buf, sizeof(buf), "%llu", (unsigned long long)v);
    if (n < 0)
        return 0;
    return lenstext_jw_raw(w, buf, (size_t)n);
}

int lenstext_jw_int(LenstextJsonWriter* w, int64_t v)
{
    char buf[24];
    int n = snprintf(buf, sizeof(buf), "%lld", (long long)v);
    if (n < 0)
        return 0;
    return lenstext_jw_raw(w, buf, (size_t)n);
}

int lenstext_jw_double(LenstextJsonWriter* w, double v)
{
    char buf[40];
    int n = snprintf(buf, sizeof(buf), "%.1f", v);
    if (n < 0)
        return 0;
    return lenstext_jw_raw(w, buf, (size_t)n);
}

char* lenstext_jw_steal(LenstextJsonWriter* w)
{
    char* out;
    if (w->failed) {
        lenstext_jw_free(w);
        return NULL;
    }
    if (!w->data) {
        out = (char*)malloc(1);
        if (out)
            out[0] = '\0';
        return out;
    }
    out = w->data;
    w->data = NULL;
    w->len = 0;
    w->cap = 0;
    return out;
}

void lenstext_jw_free(LenstextJsonWriter* w)
{
    free(w->data);
    w->data = NULL;
    w->len = 0;
    w->cap = 0;
    w->failed = 0;
}

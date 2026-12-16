#pragma once

#include "base.h"

typedef struct {
    char*  data;
    size_t len;
    size_t cap;
} strbuf;


void strbuf_init(strbuf* buf);

void strbuf_free(strbuf* buf);

void strbuf_reserve(strbuf* buf, size_t need);

void strbuf_append(strbuf* buf, const char* str);

char* strbuf_take(strbuf* buf);
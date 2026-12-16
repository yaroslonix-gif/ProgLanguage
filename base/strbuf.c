#include "strbuf.h"

void strbuf_init(strbuf* buf) {
    HARD_ASSERT(buf != NULL, NULL_ERROR);

    buf->cap = 256;
    buf->len = 0;
    buf->data = (char*)malloc(buf->cap);
    HARD_VERIFY(buf->data != NULL, NULL_ERROR);
    buf->data[0] = '\0';
}

void strbuf_free(strbuf* buf) {
    HARD_ASSERT(buf != NULL, NULL_ERROR);

    free(buf->data);
    buf->data = NULL;
    buf->len = 0;
    buf->cap = 0;
}

void strbuf_reserve(strbuf* buf, size_t need) {
    HARD_ASSERT(buf != NULL, NULL_ERROR);


    if (buf->len + need + 1 <= buf->cap) return;

    if (buf->cap == 0) buf->cap = 256;

    while (buf->len + need + 1 > buf->cap)
        buf->cap *= 2;
    
    char* new_data = (char*)realloc(buf->data, buf->cap);
    HARD_VERIFY(new_data != NULL, NULL_ERROR);
    buf->data = new_data;
}

void strbuf_append(strbuf* buf, const char* str) {
    HARD_ASSERT(buf != NULL, NULL_ERROR);
    HARD_ASSERT(str != NULL, NULL_ERROR);

    size_t str_len = strlen(str);
    strbuf_reserve(buf, str_len);
    memcpy(buf->data + buf->len, str, str_len);
    buf->len += str_len;
    buf->data[buf->len] = '\0';
}

char* strbuf_take(strbuf* buf) {
    HARD_ASSERT(buf != NULL, NULL_ERROR);

    char* str = buf->data;
    buf->data = NULL;
    buf->len = 0;
    buf->cap = 0;
    return str;
}
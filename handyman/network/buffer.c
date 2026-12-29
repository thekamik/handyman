#include "buffer.h"

#include <stdlib.h>
#include <string.h>

bool buffer_append(Buffer *buf, const void *data, size_t size) {
    size_t needed = buf->size + size + 1;

    if (needed > buf->capacity) {
        // Doubling keeps the number of reallocations low for large bodies
        size_t capacity = buf->capacity * 2 > needed ? buf->capacity * 2 : needed;
        char *grown = realloc(buf->data, capacity);
        if (!grown) return false;
        buf->data = grown;
        buf->capacity = capacity;
    }

    memcpy(buf->data + buf->size, data, size);
    buf->size += size;
    buf->data[buf->size] = '\0';
    return true;
}

bool buffer_append_str(Buffer *buf, const char *str) {
    return buffer_append(buf, str, strlen(str));
}

void buffer_free(Buffer *buf) {
    free(buf->data);
    *buf = (Buffer){0};
}

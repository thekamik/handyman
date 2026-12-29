// Growing memory buffer, internal to the network library.
#ifndef NETWORK_BUFFER_H
#define NETWORK_BUFFER_H

#include <stdbool.h>
#include <stddef.h>

// Initialize with {0}. After the first append, data is always null-terminated.
typedef struct {
    char *data;
    size_t size;      // bytes stored, without the terminating null
    size_t capacity;  // bytes allocated
} Buffer;

// Both return false when out of memory; the buffer then keeps its previous content.
bool buffer_append(Buffer *buf, const void *data, size_t size);
bool buffer_append_str(Buffer *buf, const char *str);

void buffer_free(Buffer *buf);

#endif

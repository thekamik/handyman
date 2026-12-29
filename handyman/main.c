#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <curl/curl.h>

#define BASE_URL "http://localhost:5000"

// Response body, grown as data arrives; always null-terminated once data is set
struct buffer {
    char *data;
    size_t size;
};

// Called by libcurl for every received chunk; returning less than the chunk size aborts the transfer
static size_t write_to_buffer(char *chunk, size_t size, size_t count, void *userdata) {
    struct buffer *buf = userdata;
    size_t chunk_size = size * count;

    char *data = realloc(buf->data, buf->size + chunk_size + 1);
    if (!data) return 0;

    memcpy(data + buf->size, chunk, chunk_size);
    buf->data = data;
    buf->size += chunk_size;
    buf->data[buf->size] = '\0';
    return chunk_size;
}

// Downloads the main page. Returns its HTML (the caller must free it) or NULL on error.
static char *fetch_main_page(CURL *curl) {
    struct buffer body = {0};

    curl_easy_reset(curl);  // clear options left by a previous request
    curl_easy_setopt(curl, CURLOPT_URL, BASE_URL "/");
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_to_buffer);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &body);
    curl_easy_setopt(curl, CURLOPT_FAILONERROR, 1L);  // treat HTTP status >= 400 as an error
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);

    CURLcode res = curl_easy_perform(curl);
    if (res != CURLE_OK) {
        fprintf(stderr, "GET %s/ failed: %s\n", BASE_URL, curl_easy_strerror(res));
        free(body.data);
        return NULL;
    }
    return body.data;
}

int main(void) {
    int status = EXIT_FAILURE;

    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) return status;

    CURL *curl = curl_easy_init();
    if (curl) {
        char *page = fetch_main_page(curl);
        if (page) {
            printf("%s\n", page);
            free(page);
            status = EXIT_SUCCESS;
        }
        curl_easy_cleanup(curl);
    }

    curl_global_cleanup();
    return status;
}

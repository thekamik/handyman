#include "http.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include <curl/curl.h>

#include "buffer.h"

#if LIBCURL_VERSION_NUM < 0x075500
#error "libcurl 7.85 or newer is required"
#endif

#define DEFAULT_TIMEOUT_MS 10000L
#define MAX_REDIRECTS 20L

struct HttpSession {
    CURL *curl;  // also holds the cookies and open connections
    char *base_url;
    HttpField *headers;
    size_t header_count;
    bool follow_redirects;
    long timeout_ms;
    char error[CURL_ERROR_SIZE];
};

// ---------------------------------------------------------------- Helpers

static HttpResponse *fail(HttpSession *s, const char *message) {
    snprintf(s->error, sizeof s->error, "%s", message);
    return NULL;
}

static bool field_copy(HttpField *dst, const char *name, const char *value) {
    dst->name = strdup(name);
    dst->value = strdup(value);
    if (dst->name && dst->value) return true;
    free((char *)dst->name);
    free((char *)dst->value);
    return false;
}

static void fields_free(HttpField *fields, size_t count) {
    for (size_t i = 0; i < count; i++) {
        free((char *)fields[i].name);
        free((char *)fields[i].value);
    }
    free(fields);
}

// A line break inside a header would let its value add further headers
static bool header_valid(const char *name, const char *value) {
    return *name && !strpbrk(name, "\r\n:") && !strpbrk(value, "\r\n");
}

// ---------------------------------------------------------------- Session

HttpSession *http_session_new(const char *base_url) {
    // curl counts these calls, so every session can have its own init and cleanup
    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) return NULL;

    HttpSession *s = calloc(1, sizeof *s);
    if (!s) {
        curl_global_cleanup();
        return NULL;
    }

    s->timeout_ms = DEFAULT_TIMEOUT_MS;
    s->curl = curl_easy_init();
    s->base_url = strdup(base_url);
    if (!s->curl || !s->base_url) {
        http_session_free(s);
        return NULL;
    }

    // Paths start with "/", so drop it from the end of the base URL
    size_t length = strlen(s->base_url);
    while (length > 0 && s->base_url[length - 1] == '/') s->base_url[--length] = '\0';
    return s;
}

void http_session_free(HttpSession *s) {
    if (!s) return;
    curl_easy_cleanup(s->curl);
    fields_free(s->headers, s->header_count);
    free(s->base_url);
    free(s);
    curl_global_cleanup();
}

bool http_session_set_header(HttpSession *s, const char *name, const char *value) {
    if (!header_valid(name, value ? value : "")) return false;

    HttpField field = {0};
    if (value) {
        // Prepare everything that can fail before removing the previous value
        HttpField *grown = realloc(s->headers, (s->header_count + 1) * sizeof *grown);
        if (!grown) return false;
        s->headers = grown;
        if (!field_copy(&field, name, value)) return false;
    }

    for (size_t i = 0; i < s->header_count; i++) {
        if (strcasecmp(s->headers[i].name, name) != 0) continue;
        free((char *)s->headers[i].name);
        free((char *)s->headers[i].value);
        s->headers[i] = s->headers[--s->header_count];
        break;
    }

    if (value) s->headers[s->header_count++] = field;
    return true;
}

void http_session_follow_redirects(HttpSession *s, bool follow) {
    s->follow_redirects = follow;
}

void http_session_set_timeout(HttpSession *s, long ms) {
    s->timeout_ms = ms;
}

const char *http_session_error(const HttpSession *s) {
    return s->error;
}

// ---------------------------------------------------------------- Response

const char *http_response_header(const HttpResponse *r, const char *name) {
    for (size_t i = 0; i < r->header_count; i++) {
        if (strcasecmp(r->headers[i].name, name) == 0) return r->headers[i].value;
    }
    return NULL;
}

void http_response_free(HttpResponse *r) {
    if (!r) return;
    fields_free(r->headers, r->header_count);
    free(r->body);
    free(r);
}

// Copies the headers of the last response (earlier ones belong to followed redirects)
static bool copy_headers(CURL *curl, HttpResponse *r) {
    size_t count = 0;
    struct curl_header *h = NULL;
    while ((h = curl_easy_nextheader(curl, CURLH_HEADER, -1, h))) count++;
    if (count == 0) return true;

    r->headers = calloc(count, sizeof *r->headers);
    if (!r->headers) return false;

    while (r->header_count < count && (h = curl_easy_nextheader(curl, CURLH_HEADER, -1, h))) {
        if (!field_copy(&r->headers[r->header_count], h->name, h->value)) return false;
        r->header_count++;
    }
    return true;
}

// ---------------------------------------------------------------- Requests

// Called by libcurl for every received chunk; returning less than the chunk size aborts the transfer
static size_t on_body(char *chunk, size_t size, size_t count, void *userdata) {
    return buffer_append(userdata, chunk, size * count) ? size * count : 0;
}

static bool add_header(struct curl_slist **list, const char *name, const char *value) {
    Buffer line = {0};
    // curl's syntax: "Name: value", or "Name;" for a header with an empty value
    bool ok = buffer_append_str(&line, name) && buffer_append_str(&line, *value ? ": " : ";") &&
              buffer_append_str(&line, value);
    struct curl_slist *grown = ok ? curl_slist_append(*list, line.data) : NULL;
    buffer_free(&line);
    if (!grown) return false;
    *list = grown;
    return true;
}

static bool has_field(const HttpField *fields, const char *name) {
    for (; fields && fields->name; fields++) {
        if (strcasecmp(fields->name, name) == 0) return true;
    }
    return false;
}

static bool build_headers(const HttpSession *s, const HttpField *extra, struct curl_slist **list) {
    for (size_t i = 0; i < s->header_count; i++) {
        if (has_field(extra, s->headers[i].name)) continue;
        if (!add_header(list, s->headers[i].name, s->headers[i].value)) return false;
    }
    for (const HttpField *h = extra; h && h->name; h++) {
        const char *value = h->value ? h->value : "";
        if (!header_valid(h->name, value) || !add_header(list, h->name, value)) return false;
    }
    return true;
}

static bool build_url(const HttpSession *s, const char *path, Buffer *url) {
    bool absolute = strncasecmp(path, "http://", 7) == 0 || strncasecmp(path, "https://", 8) == 0;
    if (!absolute) {
        if (!buffer_append_str(url, s->base_url)) return false;
        if (*path != '/' && !buffer_append_str(url, "/")) return false;
    }
    return buffer_append_str(url, path);
}

static void set_method_and_body(CURL *curl, const HttpRequest *req) {
    const char *method = req->method ? req->method : "GET";
    bool is_post = strcmp(method, "POST") == 0;

    if (strcmp(method, "HEAD") == 0) {
        curl_easy_setopt(curl, CURLOPT_NOBODY, 1L);
        return;
    }
    if (req->body || is_post) {
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE_LARGE, (curl_off_t)(req->body ? req->body_size : 0));
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, req->body ? req->body : "");
        if (!is_post) curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, method);
    } else if (strcmp(method, "GET") != 0) {
        curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, method);
    }
}

HttpResponse *http_request(HttpSession *s, const HttpRequest *req) {
    CURL *curl = s->curl;
    Buffer url = {0};
    Buffer body = {0};
    struct curl_slist *headers = NULL;
    HttpResponse *response = NULL;

    s->error[0] = '\0';

    if (!build_url(s, req->path, &url) || !buffer_append_str(&body, "")) {
        fail(s, "out of memory");
        goto cleanup;
    }
    if (!build_headers(s, req->headers, &headers)) {
        fail(s, "invalid header or out of memory");
        goto cleanup;
    }

    // Clears the options of the previous request; cookies and connections stay
    curl_easy_reset(curl);
    curl_easy_setopt(curl, CURLOPT_URL, url.data);
    curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "http,https");
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_COOKIEFILE, "");  // no file, only turns cookie handling on
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, s->follow_redirects ? 1L : 0L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS, MAX_REDIRECTS);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, s->timeout_ms);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_ERRORBUFFER, s->error);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, on_body);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &body);
    set_method_and_body(curl, req);

    CURLcode res = curl_easy_perform(curl);
    if (res != CURLE_OK) {
        if (!s->error[0]) fail(s, curl_easy_strerror(res));
        goto cleanup;
    }

    response = calloc(1, sizeof *response);
    if (!response || !copy_headers(curl, response)) {
        http_response_free(response);
        response = fail(s, "out of memory");
        goto cleanup;
    }
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response->status);
    response->body = body.data;
    response->body_size = body.size;
    body = (Buffer){0};  // the response owns the memory now

cleanup:
    // The handle outlives this call, so it must not keep pointers to local data
    curl_easy_reset(curl);
    curl_slist_free_all(headers);
    buffer_free(&body);
    buffer_free(&url);
    return response;
}

HttpResponse *http_get(HttpSession *s, const char *path) {
    return http_request(s, &(HttpRequest){.path = path});
}

static bool append_encoded(Buffer *buf, const char *text) {
    char *encoded = curl_easy_escape(NULL, text, 0);
    bool ok = encoded && buffer_append_str(buf, encoded);
    curl_free(encoded);
    return ok;
}

HttpResponse *http_post_form(HttpSession *s, const char *path, const HttpField *fields) {
    Buffer body = {0};
    bool ok = buffer_append_str(&body, "");

    for (const HttpField *f = fields; ok && f && f->name; f++) {
        ok = (f == fields || buffer_append_str(&body, "&")) && append_encoded(&body, f->name) &&
             buffer_append_str(&body, "=") && append_encoded(&body, f->value ? f->value : "");
    }

    HttpResponse *response = NULL;
    if (ok) {
        response = http_request(s, &(HttpRequest){
            .method = "POST",
            .path = path,
            .headers = (HttpField[]){{"Content-Type", "application/x-www-form-urlencoded"}, {0}},
            .body = body.data,
            .body_size = body.size,
        });
    } else {
        fail(s, "out of memory");
    }
    buffer_free(&body);
    return response;
}

HttpResponse *http_post_json(HttpSession *s, const char *path, const char *json) {
    return http_request(s, &(HttpRequest){
        .method = "POST",
        .path = path,
        .headers = (HttpField[]){{"Content-Type", "application/json"}, {0}},
        .body = json,
        .body_size = strlen(json),
    });
}

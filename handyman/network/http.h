// High-level HTTP client: a session sends requests and returns complete responses.
//
//     HttpSession *s = http_session_new("http://localhost:5000");
//     HttpResponse *r = http_get(s, "/");
//     if (r) printf("%ld\n%s\n", r->status, r->body);
//     else   fprintf(stderr, "%s\n", http_session_error(s));
//     http_response_free(r);
//     http_session_free(s);
#ifndef NETWORK_HTTP_H
#define NETWORK_HTTP_H

#include <stdbool.h>
#include <stddef.h>

// Name-value pair: a header or a form field. Arrays passed to functions end with {0}:
//     (HttpField[]){{"login", "admin"}, {"password", "1234"}, {0}}
typedef struct {
    const char *name;
    const char *value;
} HttpField;

// ---------------------------------------------------------------- Session

// Keeps cookies (in memory), headers sent with every request, and open connections.
// Use one session from one thread at a time.
typedef struct HttpSession HttpSession;

// base_url is put before every request path. Returns NULL when out of memory.
HttpSession *http_session_new(const char *base_url);
void http_session_free(HttpSession *s);

// Sends this header with every request, replacing its previous value; a NULL value removes it.
// Returns false for an invalid header or when out of memory.
bool http_session_set_header(HttpSession *s, const char *name, const char *value);

// Off by default: a redirect is returned as a normal 3xx response.
void http_session_follow_redirects(HttpSession *s, bool follow);

// Time limit for a whole request, 10 000 ms by default; 0 means no limit.
void http_session_set_timeout(HttpSession *s, long ms);

// Why the last request returned NULL. Valid until the next request.
const char *http_session_error(const HttpSession *s);

// ---------------------------------------------------------------- Response

typedef struct {
    long status;         // 200, 404...
    char *body;          // never NULL and always null-terminated, but may contain null bytes
    size_t body_size;
    HttpField *headers;  // in the order received, repeated headers included
    size_t header_count;
} HttpResponse;

// Value of the first header with this name (case does not matter), or NULL.
const char *http_response_header(const HttpResponse *r, const char *name);

// Accepts NULL.
void http_response_free(HttpResponse *r);

// ---------------------------------------------------------------- Requests

// All functions below return NULL only when there is no response: no connection, timeout...
// Statuses such as 403 or 404 are normal responses. Free the result with http_response_free().
// path is relative to the base URL ("/flags") or a full http(s):// URL.

HttpResponse *http_get(HttpSession *s, const char *path);

// Sends fields like an HTML form does; names and values are URL-encoded automatically.
HttpResponse *http_post_form(HttpSession *s, const char *path, const HttpField *fields);

// json is sent as given, without checking it.
HttpResponse *http_post_json(HttpSession *s, const char *path, const char *json);

typedef struct {
    const char *method;        // "GET", "PUT", "DELETE"...; NULL means GET
    const char *path;
    const HttpField *headers;  // optional; they take priority over the session's headers
    const void *body;          // optional; set Content-Type in headers
    size_t body_size;
} HttpRequest;

// Any other request.
HttpResponse *http_request(HttpSession *s, const HttpRequest *req);

#endif

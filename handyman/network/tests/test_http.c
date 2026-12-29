// Tests of the network library against the debug endpoints (/exercise0/) of test_server.
// The server address can be changed with the TEST_SERVER_URL environment variable.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "network/http.h"

#define EXIT_SKIP 77

static int failures = 0;

#define CHECK(condition)                                                    \
    do {                                                                    \
        if (!(condition)) {                                                 \
            fprintf(stderr, "%s:%d: failed: %s\n", __FILE__, __LINE__, #condition); \
            failures++;                                                     \
        }                                                                   \
    } while (0)

// Checks the status and that the body contains the text, then frees the response
static void expect(HttpSession *s, HttpResponse *r, long status, const char *text, int line) {
    if (!r) {
        fprintf(stderr, "line %d: no response: %s\n", line, http_session_error(s));
        failures++;
        return;
    }
    if (r->status != status || !strstr(r->body, text)) {
        fprintf(stderr, "line %d: expected %ld and '%s', got %ld:\n%s\n", line, status, text, r->status, r->body);
        failures++;
    }
    http_response_free(r);
}
#define EXPECT(s, response, status, text) expect(s, response, status, text, __LINE__)

static void test_methods(HttpSession *s) {
    EXPECT(s, http_get(s, "/exercise0/echo?a=1"), 200, "\"a\": \"1\"");
    EXPECT(s, http_get(s, "exercise0/echo"), 200, "\"method\": \"GET\"");
    EXPECT(s, http_get(s, "/exercise0/status/404"), 404, "status 404");

    EXPECT(s, http_request(s, &(HttpRequest){.method = "PUT", .path = "/exercise0/echo", .body = "abc", .body_size = 3}),
           200, "\"method\": \"PUT\"");
    EXPECT(s, http_request(s, &(HttpRequest){.method = "DELETE", .path = "/exercise0/echo"}), 200, "\"method\": \"DELETE\"");
    EXPECT(s, http_request(s, &(HttpRequest){.method = "POST", .path = "/exercise0/echo"}), 200, "\"body_size\": 0");
    EXPECT(s, http_request(s, &(HttpRequest){.method = "HEAD", .path = "/exercise0/echo"}), 200, "");

    // Options of earlier requests must not leak into the next one
    EXPECT(s, http_get(s, "/exercise0/echo"), 200, "\"method\": \"GET\"");
}

static void test_bodies(HttpSession *s) {
    HttpField fields[] = {{"name", "a&b=c d+ż"}, {"empty", ""}, {0}};
    EXPECT(s, http_post_form(s, "/exercise0/echo", fields), 200, "\"name\": \"a&b=c d+ż\"");
    EXPECT(s, http_post_form(s, "/exercise0/echo", fields), 200, "\"empty\": \"\"");
    EXPECT(s, http_post_json(s, "/exercise0/echo", "{\"on\": true}"), 200, "\"on\": true");

    HttpResponse *r = http_get(s, "/exercise0/bytes/100000");
    CHECK(r && r->body_size == 100000);
    for (size_t i = 0; r && i < r->body_size; i++) {
        if ((unsigned char)r->body[i] != i % 256) {
            CHECK(!"binary body differs");
            break;
        }
    }
    http_response_free(r);
}

static void test_headers(HttpSession *s) {
    HttpResponse *r = http_get(s, "/exercise0/headers");
    CHECK(r != NULL);
    if (r) {
        const char *debug = http_response_header(r, "x-debug");
        CHECK(debug && strcmp(debug, "hello") == 0);
        CHECK(http_response_header(r, "X-Missing") == NULL);

        int repeated = 0;
        for (size_t i = 0; i < r->header_count; i++) repeated += strcmp(r->headers[i].name, "X-Repeated") == 0;
        CHECK(repeated == 2);
    }
    http_response_free(r);

    CHECK(http_session_set_header(s, "X-Test", "old"));
    CHECK(http_session_set_header(s, "x-test", "session"));
    EXPECT(s, http_get(s, "/exercise0/echo"), 200, "\"X-Test\": \"session\"");

    HttpRequest req = {.path = "/exercise0/echo", .headers = (HttpField[]){{"X-Test", "request"}, {0}}};
    EXPECT(s, http_request(s, &req), 200, "\"X-Test\": \"request\"");

    CHECK(http_session_set_header(s, "X-Test", NULL));
    r = http_get(s, "/exercise0/echo");
    CHECK(r && !strstr(r->body, "X-Test"));
    http_response_free(r);

    CHECK(!http_session_set_header(s, "X-Test", "a\r\nX-Injected: b"));
}

static void test_cookies(HttpSession *s, const char *base_url) {
    EXPECT(s, http_get(s, "/exercise0/cookies/set?color=red"), 200, "cookies set");
    EXPECT(s, http_get(s, "/exercise0/echo"), 200, "\"color\": \"red\"");

    // Sessions do not share cookies
    HttpSession *other = http_session_new(base_url);
    CHECK(other != NULL);
    if (!other) return;
    EXPECT(other, http_get(other, "/exercise0/echo"), 200, "\"cookies\": {}");
    http_session_free(other);
}

static void test_redirects(HttpSession *s) {
    HttpResponse *r = http_get(s, "/exercise0/redirect/3");
    CHECK(r && r->status == 302);
    const char *location = r ? http_response_header(r, "Location") : NULL;
    CHECK(location && strcmp(location, "/exercise0/redirect/2") == 0);
    http_response_free(r);

    http_session_follow_redirects(s, true);
    r = http_get(s, "/exercise0/redirect/3");
    CHECK(r && r->status == 200 && strstr(r->body, "\"path\": \"/exercise0/echo\""));
    CHECK(r && http_response_header(r, "Location") == NULL);  // headers of the final response only
    http_response_free(r);
    http_session_follow_redirects(s, false);
}

static void test_errors(HttpSession *s) {
    http_session_set_timeout(s, 100);
    HttpResponse *r = http_get(s, "/exercise0/delay/1000");
    CHECK(r == NULL);
    CHECK(http_session_error(s)[0] != '\0');
    http_response_free(r);
    http_session_set_timeout(s, 10000);

    // The session still works after an error
    EXPECT(s, http_get(s, "/exercise0/status/200"), 200, "status 200");
    CHECK(http_session_error(s)[0] == '\0');
}

int main(void) {
    const char *base_url = getenv("TEST_SERVER_URL");
    if (!base_url) base_url = "http://localhost:5000";

    HttpSession *s = http_session_new(base_url);
    if (!s) return EXIT_FAILURE;

    HttpResponse *r = http_get(s, "/exercise0/");
    if (!r) {
        fprintf(stderr, "skipped, no test server at %s: %s\n", base_url, http_session_error(s));
        http_session_free(s);
        return EXIT_SKIP;
    }
    http_response_free(r);

    test_methods(s);
    test_bodies(s);
    test_headers(s);
    test_cookies(s, base_url);
    test_redirects(s);
    test_errors(s);
    http_session_free(s);

    if (failures) {
        fprintf(stderr, "%d check(s) failed\n", failures);
        return EXIT_FAILURE;
    }
    printf("all checks passed\n");
    return EXIT_SUCCESS;
}

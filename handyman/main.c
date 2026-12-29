#include <stdio.h>
#include <stdlib.h>

#include "network/http.h"

#define BASE_URL "http://localhost:5000"

int main(void) {
    HttpSession *session = http_session_new(BASE_URL);
    if (!session) return EXIT_FAILURE;

    HttpResponse *page = http_get(session, "/");
    if (page) {
        printf("HTTP %ld, %zu bytes\n%s\n", page->status, page->body_size, page->body);
    } else {
        fprintf(stderr, "GET / failed: %s\n", http_session_error(session));
    }

    int status = page ? EXIT_SUCCESS : EXIT_FAILURE;
    http_response_free(page);
    http_session_free(session);
    return status;
}

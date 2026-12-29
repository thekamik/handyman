# handyman

A C program that automates solving the [`test_server`](../test_server/) exercises with [libcurl](https://curl.se/libcurl/).

**Status:** the program downloads the main page of the test server and prints its HTML. It does not solve any exercises yet.

The server address is set by `BASE_URL` in `main.c`.

## Requirements

- C compiler with C17 support (GCC or Clang)
- CMake 3.20 or newer
- libcurl 7.85 or newer, with development headers

| System                         | Command                                                          |
|--------------------------------|------------------------------------------------------------------|
| Arch Linux                     | `sudo pacman -S --needed base-devel cmake curl`                  |
| Debian, Ubuntu, Raspberry Pi OS | `sudo apt install build-essential cmake libcurl4-openssl-dev`   |

## Build and run

From the repository root:

```bash
cmake -S handyman -B handyman/build      # configure, needed once
cmake --build handyman/build             # compile, repeat after every code change
./handyman/build/handyman
```

For debugging with gdb, configure with debug symbols:

```bash
cmake -S handyman -B handyman/build -DCMAKE_BUILD_TYPE=Debug
```

For a clean build, delete `handyman/build/` and configure again. To add a source file, list it in `add_executable` in `CMakeLists.txt`, or in `add_library` in `network/CMakeLists.txt` if it belongs to the library.

## Code structure

```
handyman/
├── CMakeLists.txt        # program, links the network library
├── main.c                # program logic, does not use curl directly
└── network/              # HTTP library built on libcurl
    ├── CMakeLists.txt
    ├── http.h            # public API: session, requests, response
    ├── http.c
    ├── buffer.h, buffer.c  # internal: growing memory buffer
    └── tests/test_http.c
```

## The network library

A session keeps cookies, common headers and open connections between requests:

```c
#include "network/http.h"

HttpSession *s = http_session_new("http://localhost:5000");
http_session_set_header(s, "User-Agent", "handyman/1.0");

HttpResponse *r = http_post_form(s, "/flags", (HttpField[]){{"flag", "handyman{...}"}, {0}});
if (r) {
    const char *type = http_response_header(r, "Content-Type");
    printf("%ld %s\n%s\n", r->status, type ? type : "-", r->body);
} else {
    fprintf(stderr, "%s\n", http_session_error(s));
}

http_response_free(r);
http_session_free(s);
```

- Requests: `http_get`, `http_post_form`, `http_post_json`, and `http_request` for other methods, extra headers or a custom body.
- `NULL` means there was no response, e.g. no connection or a timeout. Statuses such as 403 and 404 are normal responses.
- Redirects are not followed by default, so every step can be inspected. Turn them on with `http_session_follow_redirects(s, true)`.
- The time limit is 10 seconds; change it with `http_session_set_timeout`.

All functions are described in [`network/http.h`](network/http.h).

## Tests

The tests use the debug endpoints (`/exercise0/`) of the test server, so start it first. They do not change exercise progress.

```bash
ctest --test-dir handyman/build --output-on-failure
```

If the server is not running, the test is reported as skipped. To use another address:

```bash
TEST_SERVER_URL=http://<Pi-IP>:8000 ctest --test-dir handyman/build --output-on-failure
```

## Working with the test server

Start the server first, as described in [`test_server/README.md`](../test_server/README.md). By default it runs at http://localhost:5000.

Exercises open one at a time. To unlock the next one, submit the flag on the `/flags` page, or send a POST request to `/flags` with the form field `flag`.

## Viewing requests in mitmproxy

libcurl reads the proxy address from the `http_proxy` environment variable, so no code change is needed. With mitmproxy listening on port 8080:

```bash
http_proxy=http://127.0.0.1:8080 ./handyman/build/handyman
```

If requests do not show up, check that `no_proxy` does not contain `localhost`.

## Documentation

- [libcurl tutorial](https://curl.se/libcurl/c/libcurl-tutorial.html)
- [curl_easy_setopt options](https://curl.se/libcurl/c/curl_easy_setopt.html)

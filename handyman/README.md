# handyman

A C++ program that automates solving the [`test_server`](../test_server/) exercises with [libcurl](https://curl.se/libcurl/).

**Status:** the program downloads the main page of the test server and prints its HTML. It does not solve any exercises yet.

The server address is set in `main.cpp`.

## Requirements

- C++ compiler with C++20 support (GCC 11 or newer, or a recent Clang)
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
├── main.cpp              # program logic, does not use curl directly
└── network/              # HTTP library built on libcurl
    ├── CMakeLists.txt
    ├── http.hpp          # public API: Session, Request, Response, Error
    ├── http.cpp          # implementation, the only file that uses curl
    └── tests/test_http.cpp
```

## The network library

A session keeps cookies, common headers and open connections between requests:

```cpp
#include "network/http.hpp"

http::Session session("http://localhost:5000");
session.set_header("User-Agent", "handyman/1.0");

http::Response response = session.post_form("/flags", {{"flag", "handyman{...}"}});
std::cout << response.status << "\n" << response.body << "\n";

if (auto type = response.header("Content-Type")) {
    std::cout << *type << "\n";
}
```

Other methods, extra headers and custom bodies go through `request`:

```cpp
session.request({.method = "PUT", .path = "/exercise0/echo", .headers = {{"X-Test", "1"}}, .body = "abc"});
```

- `http::Error` is thrown when there is no response, e.g. no connection or a timeout. Statuses such as 403 and 404 are normal responses; `response.ok()` is true for 2xx.
- Redirects are not followed by default, so every step can be inspected. Turn them on with `session.follow_redirects(true)`.
- The time limit is 10 seconds. Change it with `session.set_timeout(2s)` (needs `using namespace std::chrono_literals`).

The whole API is described in [`network/http.hpp`](network/http.hpp).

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

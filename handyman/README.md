# handyman

A C program that automates solving the [`test_server`](../test_server/) exercises with [libcurl](https://curl.se/libcurl/).

**Status:** the program downloads the main page of the test server and prints its HTML. It does not solve any exercises yet.

The server address is set by `BASE_URL` in `main.c`.

## Requirements

- C compiler with C17 support (GCC or Clang)
- CMake 3.20 or newer
- libcurl with development headers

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

For a clean build, delete `handyman/build/` and configure again. To add a source file, list it in `add_executable` in `CMakeLists.txt`.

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

# handyman

A learning project about analysing and automating network traffic, using mitmproxy and libcurl.

| Directory                      | Description                                                                 |
|--------------------------------|-----------------------------------------------------------------------------|
| [`test_server/`](test_server/) | Flask CTF: 20 exercises with flags and progress tracking (pages in Polish)  |
| [`handyman/`](handyman/)       | C++ program that automates solving the exercises with libcurl                 |

Setup details and troubleshooting are in the README of each directory.

## Quick start

### 1. Get the code

```bash
git clone <repository-url> handyman
cd handyman
```

### 2. Start the test server

```bash
cd test_server
python3 -m venv .venv
.venv/bin/pip install -r requirements.txt
.venv/bin/flask --app app run --debug
```

The site is at http://127.0.0.1:5000. To run it on a Raspberry Pi, see [`test_server/README.md`](test_server/README.md).

### 3. Build and run handyman

In a second terminal, from the repository root:

```bash
cmake -S handyman -B handyman/build
cmake --build handyman/build
./handyman/build/handyman
```

Requirements and other build options: [`handyman/README.md`](handyman/README.md).

### 4. Inspect the traffic with mitmproxy (optional)

Install mitmproxy (Arch Linux: `sudo pacman -S mitmproxy`, elsewhere: `pipx install mitmproxy`) and start it:

```bash
mitmproxy --listen-host 127.0.0.1 --listen-port 8080
```

Then set the HTTP proxy in your browser to `127.0.0.1`, port `8080`, and open the test server.

# test_server: handyman CTF

A Flask application with exercises for learning how to analyse HTTP traffic. Each exercise hides a flag, `handyman{...}`, which is found in the traffic rather than on the page itself. Exercises are ordered from easiest to hardest. The pages are in Polish.

| Address       | Purpose                       |
|---------------|-------------------------------|
| `/`           | list of exercises             |
| `/flags`      | submit flags and see progress |
| `/exerciseN/` | exercise number N             |
| `/exercise0/` | debug endpoints, no flag      |

Exercise N opens once exercise N-1 is solved. To open all of them, set `LOCK_EXERCISES = False` in `app.py`.

## Installation

```bash
cd test_server
python3 -m venv .venv
.venv/bin/pip install -r requirements.txt
```

Run the last command again after every `git pull`, in case dependencies have changed.

## Running locally

```bash
cd test_server
.venv/bin/flask --app app run --debug
```

The site is at http://127.0.0.1:5000. With `--debug` the server reloads after every code change and shows error details.

## Running on a Raspberry Pi (LAN access)

```bash
cd test_server
.venv/bin/flask --app app run --host 0.0.0.0 --port 8000
```

- `--host 0.0.0.0` listens on all network interfaces. Without it Flask listens only on `127.0.0.1` and other computers cannot connect.
- From another computer, open `http://<Pi-IP>:8000`. Run `hostname -I` on the Pi to find its address. `http://raspberrypi.local:8000` usually works too.
- Do not use `--debug` on the Pi: debug mode allows running Python code from the error page.
- Reserve a fixed IP address for the Pi in your router's DHCP settings, so the address does not change after a restart.

If the site does not open from another computer:

1. Check that the server was started with `--host 0.0.0.0`.
2. If the Pi runs a firewall, open the port: `sudo ufw allow 8000/tcp`.
3. Check that both devices are on the same network.

## Viewing traffic with mitmproxy

Install mitmproxy on the computer you solve the exercises from (Arch Linux: `sudo pacman -S mitmproxy`, elsewhere: `pipx install mitmproxy`). There are two ways to route traffic through it:

```bash
# Regular mode: set the browser's HTTP proxy to 127.0.0.1:8080, then open the server's address
mitmproxy --listen-host 127.0.0.1 --listen-port 8080

# Reverse mode: no browser setup, open http://127.0.0.1:8080
mitmproxy --mode reverse:http://127.0.0.1:5000 --listen-host 127.0.0.1 --listen-port 8080
```

If the server runs on a Pi, use `http://<Pi-IP>:8000` as the reverse target.

If the site works but the mitmproxy list stays empty in regular mode, the browser is bypassing the proxy. Firefox does this for localhost: set `network.proxy.allow_hijacking_localhost` to `true` in `about:config`, or use reverse mode.

## Debug endpoints (exercise 0)

`/exercise0/` helps to test HTTP clients. It is always open and does not count towards progress. The [tests of the `handyman` program](../handyman/README.md#tests) use it.

| Address                           | Response                                                      |
|-----------------------------------|---------------------------------------------------------------|
| `/exercise0/echo`                 | the received request as JSON (GET, POST, PUT, PATCH, DELETE)  |
| `/exercise0/status/<code>`        | the given status code (200-599)                               |
| `/exercise0/headers`              | a custom header and a header repeated twice                   |
| `/exercise0/cookies/set?name=val` | sets a cookie for every query parameter                       |
| `/exercise0/redirect/<count>`     | the given number of redirects (up to 20), ending at `/echo`   |
| `/exercise0/delay/<ms>`           | an answer after the given time (up to 5000 ms)                |
| `/exercise0/bytes/<count>`        | the given number of binary bytes (up to 1 MiB)                |

## Flags and progress

On first use the application creates files in `instance/`, which is not tracked by git:

- `secret.key`: random key the flags are computed from, so the source code does not reveal them. Deleting it changes every flag.
- `progress.db`: SQLite database of solved exercises. Reset it with the button on `/flags` or by deleting the file.

## Code structure

```
test_server/
├── app.py                 # creates the Flask app, registers exercises, exercise lock
├── core/                  # platform: flags, progress database, landing and flags pages
├── exercises/
│   ├── __init__.py        # finds every exerciseN folder automatically
│   └── exercise1/
│       ├── __init__.py    # NUMBER, TITLE, CATEGORY, routes (Blueprint)
│       ├── README.md      # theory behind the exercise (exercises 1-11, in Polish)
│       └── templates/exercise1.html
├── templates/             # shared layout, landing page, flags page, exercise_base.html
└── static/                # style.css, logo.png
```

To add an exercise, copy an existing exercise folder, rename the folder and its template, and change `NUMBER`, `TITLE` and `CATEGORY` in `__init__.py`. The application finds it automatically.

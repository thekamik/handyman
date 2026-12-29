# handyman

A Rust program that automates solving the [`test_server`](../test_server/) exercises with [reqwest](https://docs.rs/reqwest).

**Status:** the program downloads the main page of the test server and prints its HTML. It does not solve any exercises yet.

The server address is set by `BASE_URL` in `src/main.rs`.

## Requirements

Rust 1.88 or newer with Cargo: https://www.rust-lang.org/tools/install

Cargo downloads the libraries listed in `Cargo.toml` during the first build.

## Build and run

From the `handyman/` directory:

```bash
cargo run              # build and run
cargo build --release  # optimized program in target/release/handyman
```

## Code structure

```
handyman/
├── Cargo.toml        # dependencies
├── Cargo.lock        # exact dependency versions
├── src/
│   ├── main.rs       # the program
│   ├── lib.rs        # shared code, used by the program and the tests
│   └── session.rs    # Session: reqwest client with a base URL
└── tests/session.rs
```

## Sending requests

A `Session` keeps cookies and open connections between requests:

```rust
use handyman::Session;

let session = Session::new("http://localhost:5000")?;

// GET with an extra header
let response = session.get("/exercise0/echo").header("X-Test", "1").send()?;
println!("{}", response.status());
println!("{:?}", response.headers().get("Content-Type"));
println!("{}", response.text()?);

// POST with a form; use .json(...) for JSON
session.post("/flags").form(&[("flag", "handyman{...}")]).send()?;
```

- `send()` returns an error only when there is no response, e.g. no connection or a timeout. Statuses such as 403 and 404 are normal responses.
- Redirects are not followed by default, so every step can be inspected.
- The time limit is 10 seconds. Change it for one request with `.timeout(...)`.
- Only `http://` addresses work. For HTTPS, add a TLS feature such as `rustls` to `reqwest` in `Cargo.toml`.

To change the settings of a whole session, start from the default ones:

```rust
let builder = Session::client_builder().redirect(reqwest::redirect::Policy::limited(10));
let session = Session::with_client("http://localhost:5000", builder)?;
```

## Tests

The tests use the debug endpoints (`/exercise0/`) of the test server, so start it first. Without it they fail. They do not change exercise progress.

```bash
cargo test
```

To use another address:

```bash
TEST_SERVER_URL=http://<Pi-IP>:8000 cargo test
```

## Working with the test server

Start the server first, as described in [`test_server/README.md`](../test_server/README.md). By default it runs at http://localhost:5000.

Exercises open one at a time. To unlock the next one, submit the flag on the `/flags` page, or send a POST request to `/flags` with the form field `flag`.

## Viewing requests in mitmproxy

reqwest reads the proxy address from the `http_proxy` environment variable, so no code change is needed. With mitmproxy listening on port 8080:

```bash
http_proxy=http://127.0.0.1:8080 cargo run
```

If requests do not show up, check that `no_proxy` does not contain `localhost`.

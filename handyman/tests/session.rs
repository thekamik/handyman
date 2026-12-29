//! Tests of `Session` against the debug endpoints (/exercise0/) of test_server, which must be running.
//! The server address can be changed with the TEST_SERVER_URL environment variable.

use std::time::Duration;

use handyman::Session;
use reqwest::blocking::RequestBuilder;
use reqwest::{Method, StatusCode, redirect};
use serde_json::{Value, json};

fn base_url() -> String {
    std::env::var("TEST_SERVER_URL").unwrap_or_else(|_| "http://localhost:5000".to_owned())
}

fn session() -> Session {
    Session::new(&base_url()).unwrap()
}

/// Sends a request to /exercise0/echo and returns the server's description of it.
fn echo(request: RequestBuilder) -> Value {
    let response = request
        .send()
        .expect("no response, is test_server running?");
    assert_eq!(response.status(), StatusCode::OK);
    response.json().unwrap()
}

#[test]
fn sends_methods_and_query() {
    let session = session();
    assert_eq!(
        echo(session.get("/exercise0/echo?a=1"))["query"],
        json!({"a": "1"})
    );
    assert_eq!(echo(session.get("exercise0/echo"))["method"], "GET");
    assert_eq!(
        echo(session.get(&format!("{}/exercise0/echo", base_url())))["method"],
        "GET"
    );
    assert_eq!(
        echo(session.request(Method::DELETE, "/exercise0/echo"))["method"],
        "DELETE"
    );

    let put = echo(session.request(Method::PUT, "/exercise0/echo").body("abc"));
    assert_eq!(
        (&put["method"], &put["body"]),
        (&json!("PUT"), &json!("abc"))
    );
}

#[test]
fn accepts_trailing_slash_in_base_url() {
    let session = Session::new(&format!("{}/", base_url())).unwrap();
    assert_eq!(
        echo(session.get("/exercise0/echo"))["path"],
        "/exercise0/echo"
    );
}

#[test]
fn sends_form_and_json() {
    let session = session();
    let form = echo(
        session
            .post("/exercise0/echo")
            .form(&[("name", "a&b=c d+ż"), ("empty", "")]),
    );
    assert_eq!(form["form"], json!({"name": "a&b=c d+ż", "empty": ""}));

    let body = json!({"on": true});
    assert_eq!(
        echo(session.post("/exercise0/echo").json(&body))["json"],
        body
    );
}

#[test]
fn receives_binary_body() {
    let body = session()
        .get("/exercise0/bytes/100000")
        .send()
        .unwrap()
        .bytes()
        .unwrap();
    let expected: Vec<u8> = (0..100_000).map(|i| (i % 256) as u8).collect();
    assert!(body == expected, "binary body differs");
}

#[test]
fn sends_and_receives_headers() {
    let session = session();
    let response = session.get("/exercise0/headers").send().unwrap();
    assert_eq!(response.headers()["x-debug"], "hello");
    assert_eq!(response.headers().get_all("X-Repeated").iter().count(), 2);
    assert!(response.headers().get("X-Missing").is_none());

    let request = session.get("/exercise0/echo").header("X-Test", "value");
    assert_eq!(echo(request)["headers"]["X-Test"], "value");
}

#[test]
fn keeps_cookies_within_one_session() {
    let first = session();
    first
        .get("/exercise0/cookies/set?color=red")
        .send()
        .unwrap();
    assert_eq!(
        echo(first.get("/exercise0/echo"))["cookies"],
        json!({"color": "red"})
    );
    assert_eq!(echo(session().get("/exercise0/echo"))["cookies"], json!({}));
}

#[test]
fn returns_error_statuses_as_responses() {
    let response = session().get("/exercise0/status/404").send().unwrap();
    assert_eq!(response.status(), StatusCode::NOT_FOUND);
}

#[test]
fn follows_redirects_only_when_asked() {
    let response = session().get("/exercise0/redirect/3").send().unwrap();
    assert_eq!(response.status(), StatusCode::FOUND);
    assert_eq!(response.headers()["Location"], "/exercise0/redirect/2");

    let builder = Session::client_builder().redirect(redirect::Policy::limited(10));
    let following = Session::with_client(&base_url(), builder).unwrap();
    assert_eq!(
        echo(following.get("/exercise0/redirect/3"))["path"],
        "/exercise0/echo"
    );
}

#[test]
fn reports_timeout_and_recovers() {
    let session = session();
    let slow = session
        .get("/exercise0/delay/1000")
        .timeout(Duration::from_millis(100));
    assert!(slow.send().unwrap_err().is_timeout());
    assert!(
        session
            .get("/exercise0/status/200")
            .send()
            .unwrap()
            .status()
            .is_success()
    );
}

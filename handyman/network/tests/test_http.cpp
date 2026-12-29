// Tests of the network library against the debug endpoints (/exercise0/) of test_server.
// The server address can be changed with the TEST_SERVER_URL environment variable.

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <source_location>
#include <string>
#include <utility>

#include "network/http.hpp"

using namespace std::chrono_literals;

namespace {

constexpr int exit_skip = 77;
int failures = 0;

void check(bool condition, std::source_location where = std::source_location::current()) {
    if (condition) return;
    std::cerr << where.file_name() << ":" << where.line() << ": check failed\n";
    failures++;
}

bool contains(const http::Response& response, std::string_view text) {
    return response.body.find(text) != std::string::npos;
}

template <typename Exception, typename Function>
bool throws(Function function) {
    try {
        function();
    } catch (const Exception&) {
        return true;
    }
    return false;
}

void test_methods(http::Session& session) {
    check(contains(session.get("/exercise0/echo?a=1"), R"("a": "1")"));
    check(contains(session.get("exercise0/echo"), R"("method": "GET")"));

    http::Response missing = session.get("/exercise0/status/404");
    check(missing.status == 404 && !missing.ok());

    http::Response put = session.request({.method = "PUT", .path = "/exercise0/echo", .body = "abc"});
    check(contains(put, R"("method": "PUT")") && contains(put, R"("body": "abc")"));
    check(contains(session.request({.method = "DELETE", .path = "/exercise0/echo"}), R"("method": "DELETE")"));
    check(contains(session.request({.method = "POST", .path = "/exercise0/echo"}), R"("body_size": 0)"));

    http::Response head = session.request({.method = "HEAD", .path = "/exercise0/echo"});
    check(head.ok() && head.body.empty());

    // Options of earlier requests must not leak into the next one
    check(contains(session.get("/exercise0/echo"), R"("method": "GET")"));
}

void test_bodies(http::Session& session) {
    http::Response form = session.post_form("/exercise0/echo", {{"name", "a&b=c d+ż"}, {"empty", ""}});
    check(contains(form, R"("name": "a&b=c d+ż")") && contains(form, R"("empty": "")"));

    check(contains(session.post_json("/exercise0/echo", R"({"on": true})"), R"("on": true)"));

    std::string expected;
    for (int i = 0; i < 100'000; i++) expected += static_cast<char>(i % 256);
    check(session.get("/exercise0/bytes/100000").body == expected);
}

void test_headers(http::Session& session) {
    http::Response response = session.get("/exercise0/headers");
    check(response.header("x-debug") == "hello");
    check(!response.header("X-Missing"));
    check(std::ranges::count(response.headers, "X-Repeated", &http::Field::name) == 2);

    session.set_header("X-Test", "old");
    session.set_header("x-test", "session");
    check(contains(session.get("/exercise0/echo"), R"("X-Test": "session")"));
    check(contains(session.request({.path = "/exercise0/echo", .headers = {{"X-Test", "request"}}}),
                   R"("X-Test": "request")"));

    session.remove_header("X-Test");
    check(!contains(session.get("/exercise0/echo"), "X-Test"));

    check(throws<std::invalid_argument>([&] { session.set_header("X-Test", "a\r\nX-Injected: b"); }));
}

void test_cookies(http::Session& session, const std::string& base_url) {
    check(session.get("/exercise0/cookies/set?color=red").ok());
    check(contains(session.get("/exercise0/echo"), R"("color": "red")"));

    // Sessions do not share cookies
    http::Session other(base_url);
    check(contains(other.get("/exercise0/echo"), R"("cookies": {})"));

    // Moving a session keeps its cookies
    other = std::move(session);
    session = std::move(other);
    check(contains(session.get("/exercise0/echo"), R"("color": "red")"));
}

void test_redirects(http::Session& session) {
    http::Response step = session.get("/exercise0/redirect/3");
    check(step.status == 302 && step.header("Location") == "/exercise0/redirect/2");

    session.follow_redirects(true);
    http::Response last = session.get("/exercise0/redirect/3");
    check(last.ok() && contains(last, R"("path": "/exercise0/echo")"));
    check(!last.header("Location"));  // headers of the final response only
    session.follow_redirects(false);
}

void test_errors(http::Session& session) {
    session.set_timeout(100ms);
    check(throws<http::Error>([&] { session.get("/exercise0/delay/1000"); }));
    session.set_timeout(10s);

    // The session still works after an error
    check(session.get("/exercise0/status/200").ok());
}

}  // namespace

int main() {
    const char* custom_url = std::getenv("TEST_SERVER_URL");
    const std::string base_url = custom_url ? custom_url : "http://localhost:5000";
    http::Session session(base_url);

    try {
        session.get("/exercise0/");
    } catch (const http::Error& error) {
        std::cerr << "skipped, no test server: " << error.what() << "\n";
        return exit_skip;
    }

    try {
        test_methods(session);
        test_bodies(session);
        test_headers(session);
        test_cookies(session, base_url);
        test_redirects(session);
        test_errors(session);
    } catch (const std::exception& error) {
        std::cerr << "unexpected exception: " << error.what() << "\n";
        failures++;
    }

    if (failures > 0) {
        std::cerr << failures << " check(s) failed\n";
        return EXIT_FAILURE;
    }
    std::cout << "all checks passed\n";
}

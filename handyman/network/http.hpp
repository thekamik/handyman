// High-level HTTP client: a session sends requests and returns complete responses.
//
//     http::Session session("http://localhost:5000");
//     http::Response page = session.get("/");
//     std::cout << page.status << "\n" << page.body;
#pragma once

#include <chrono>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace http {

// A header or a form field
struct Field {
    std::string name;
    std::string value;
};
using Fields = std::vector<Field>;

// Thrown when there is no response: no connection, timeout...
// Statuses such as 403 or 404 are normal responses, not errors.
class Error : public std::runtime_error {
    using std::runtime_error::runtime_error;
};

struct Request {
    std::string method = "GET";
    std::string path{};  // relative to the session's base URL, or a full http(s):// URL
    Fields headers{};    // take priority over the session's headers
    std::string body{};  // set Content-Type in headers
};

struct Response {
    long status = 0;
    std::string body{};  // may hold binary data
    Fields headers{};    // in the order received, repeated headers included

    // True for 2xx statuses
    bool ok() const;

    // Value of the first header with this name (case does not matter)
    std::optional<std::string> header(std::string_view name) const;
};

// Keeps cookies (in memory), headers sent with every request, and open connections.
// Use one session from one thread at a time.
class Session {
public:
    explicit Session(std::string base_url);
    ~Session();
    Session(Session&&) noexcept;
    Session& operator=(Session&&) noexcept;

    Response get(const std::string& path);
    Response post_form(const std::string& path, const Fields& fields);  // URL-encodes the fields
    Response post_json(const std::string& path, const std::string& json);
    Response request(const Request& request);  // any other method, headers or body

    // Sent with every request; setting the same name again replaces the value
    void set_header(const std::string& name, const std::string& value);
    void remove_header(std::string_view name);

    // Off by default: a redirect is returned as a normal 3xx response
    void follow_redirects(bool follow);

    // Limit for a whole request, 10 seconds by default; 0 means no limit
    void set_timeout(std::chrono::milliseconds timeout);

private:
    // Defined in http.cpp, so that users of this header do not need curl
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace http

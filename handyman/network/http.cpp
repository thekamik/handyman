#include "http.hpp"

#include <algorithm>
#include <new>
#include <utility>

#include <curl/curl.h>
#include <strings.h>

#if LIBCURL_VERSION_NUM < 0x075500
#error "libcurl 7.85 or newer is required"
#endif

namespace http {
namespace {

constexpr long max_redirects = 20;

// ---------------------------------------------------------------- curl resources, freed automatically

struct CurlDeleter {
    void operator()(CURL* curl) const { curl_easy_cleanup(curl); }
    void operator()(curl_slist* list) const { curl_slist_free_all(list); }
    void operator()(char* text) const { curl_free(text); }
};
using CurlHandle = std::unique_ptr<CURL, CurlDeleter>;
using CurlList = std::unique_ptr<curl_slist, CurlDeleter>;
using CurlString = std::unique_ptr<char, CurlDeleter>;

// curl counts these calls, so every session can have its own init and cleanup
struct CurlGlobal {
    CurlGlobal() {
        if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) throw Error("cannot initialize libcurl");
    }
    ~CurlGlobal() { curl_global_cleanup(); }
    CurlGlobal(const CurlGlobal&) = delete;
    CurlGlobal& operator=(const CurlGlobal&) = delete;
};

// ---------------------------------------------------------------- Headers

bool same_name(std::string_view a, std::string_view b) {
    return a.size() == b.size() && strncasecmp(a.data(), b.data(), a.size()) == 0;
}

auto find_field(const Fields& fields, std::string_view name) {
    return std::ranges::find_if(fields, [&](const Field& field) { return same_name(field.name, name); });
}

bool has_field(const Fields& fields, std::string_view name) {
    return find_field(fields, name) != fields.end();
}

void check_header(const Field& header) {
    using namespace std::string_view_literals;
    // A line break inside a header would let its value add further headers
    bool valid = !header.name.empty() && header.name.find_first_of("\r\n:\0"sv) == std::string::npos &&
                 header.value.find_first_of("\r\n\0"sv) == std::string::npos;
    if (!valid) throw std::invalid_argument("invalid header: " + header.name);
}

CurlList to_curl_list(const Fields& headers) {
    CurlList list;
    for (const Field& header : headers) {
        check_header(header);
        // curl's syntax: "Name: value", or "Name;" for a header with an empty value
        std::string line = header.value.empty() ? header.name + ";" : header.name + ": " + header.value;
        curl_slist* extended = curl_slist_append(list.get(), line.c_str());
        if (!extended) throw std::bad_alloc();
        list.release();  // now owned by `extended`
        list.reset(extended);
    }
    return list;
}

// Headers of the last response (earlier ones belong to followed redirects)
Fields read_headers(CURL* curl) {
    Fields headers;
    curl_header* header = nullptr;
    while ((header = curl_easy_nextheader(curl, CURLH_HEADER, -1, header))) {
        headers.push_back({header->name, header->value});
    }
    return headers;
}

// ---------------------------------------------------------------- Body and URL

// Called by libcurl for every received chunk
size_t on_body(char* chunk, size_t size, size_t count, void* body) {
    try {
        static_cast<std::string*>(body)->append(chunk, size * count);
        return size * count;
    } catch (const std::exception&) {
        return CURL_WRITEFUNC_ERROR;  // exceptions must not pass through C code
    }
}

std::string url_encode(const std::string& text) {
    if (text.empty()) return "";  // curl treats length 0 as "use strlen"
    CurlString encoded(curl_easy_escape(nullptr, text.data(), static_cast<int>(text.size())));
    if (!encoded) throw std::bad_alloc();
    return encoded.get();
}

std::string encode_form(const Fields& fields) {
    std::string body;
    for (const Field& field : fields) {
        if (!body.empty()) body += '&';
        body += url_encode(field.name) + '=' + url_encode(field.value);
    }
    return body;
}

std::string join_url(const std::string& base_url, const std::string& path) {
    if (path.starts_with("http://") || path.starts_with("https://")) return path;
    return base_url + (path.starts_with('/') ? "" : "/") + path;
}

void set_method_and_body(CURL* curl, const Request& request) {
    if (request.method == "HEAD") {
        curl_easy_setopt(curl, CURLOPT_NOBODY, 1L);
        return;
    }

    bool is_post = request.method == "POST";
    if (is_post || !request.body.empty()) {
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE_LARGE, static_cast<curl_off_t>(request.body.size()));
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, request.body.data());
    }

    // curl already uses GET without a body and POST with one
    bool is_plain_get = request.method == "GET" && request.body.empty();
    if (!is_post && !is_plain_get) curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, request.method.c_str());
}

}  // namespace

// ---------------------------------------------------------------- Response

bool Response::ok() const {
    return status >= 200 && status < 300;
}

std::optional<std::string> Response::header(std::string_view name) const {
    auto found = find_field(headers, name);
    if (found == headers.end()) return std::nullopt;
    return found->value;
}

// ---------------------------------------------------------------- Session

struct Session::Impl {
    CurlGlobal global;  // first member: initialized before the handle, cleaned up after it
    CurlHandle curl{curl_easy_init()};  // also holds the cookies and open connections
    std::string base_url;
    Fields headers;
    bool follow_redirects = false;
    std::chrono::milliseconds timeout = std::chrono::seconds(10);

    Fields merge_headers(const Fields& extra) const {
        Fields merged = extra;
        for (const Field& header : headers) {
            if (!has_field(extra, header.name)) merged.push_back(header);
        }
        return merged;
    }
};

Session::Session(std::string base_url) : impl_(std::make_unique<Impl>()) {
    if (!impl_->curl) throw Error("cannot create a curl handle");

    // Paths start with "/", so drop it from the end of the base URL
    while (base_url.ends_with('/')) base_url.pop_back();
    impl_->base_url = std::move(base_url);
}

// Defined here because Impl is incomplete in the header
Session::~Session() = default;
Session::Session(Session&&) noexcept = default;
Session& Session::operator=(Session&&) noexcept = default;

Response Session::get(const std::string& path) {
    return request({.path = path});
}

Response Session::post_form(const std::string& path, const Fields& fields) {
    return request({
        .method = "POST",
        .path = path,
        .headers = {{"Content-Type", "application/x-www-form-urlencoded"}},
        .body = encode_form(fields),
    });
}

Response Session::post_json(const std::string& path, const std::string& json) {
    return request({
        .method = "POST",
        .path = path,
        .headers = {{"Content-Type", "application/json"}},
        .body = json,
    });
}

Response Session::request(const Request& request) {
    CURL* curl = impl_->curl.get();
    std::string url = join_url(impl_->base_url, request.path);
    CurlList headers = to_curl_list(impl_->merge_headers(request.headers));
    char error[CURL_ERROR_SIZE] = "";
    Response response;

    // Clears the options of the previous request; cookies and connections stay
    curl_easy_reset(curl);
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "http,https");
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers.get());
    curl_easy_setopt(curl, CURLOPT_COOKIEFILE, "");  // no file, only turns cookie handling on
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, impl_->follow_redirects ? 1L : 0L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS, max_redirects);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, static_cast<long>(impl_->timeout.count()));
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_ERRORBUFFER, error);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, on_body);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response.body);
    set_method_and_body(curl, request);

    CURLcode result = curl_easy_perform(curl);
    curl_easy_setopt(curl, CURLOPT_ERRORBUFFER, nullptr);  // the handle outlives this local buffer
    if (result != CURLE_OK) {
        throw Error(request.method + " " + url + ": " + (*error ? error : curl_easy_strerror(result)));
    }

    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response.status);
    response.headers = read_headers(curl);
    return response;
}

void Session::set_header(const std::string& name, const std::string& value) {
    Field header{name, value};
    check_header(header);
    remove_header(name);
    impl_->headers.push_back(std::move(header));
}

void Session::remove_header(std::string_view name) {
    std::erase_if(impl_->headers, [&](const Field& header) { return same_name(header.name, name); });
}

void Session::follow_redirects(bool follow) {
    impl_->follow_redirects = follow;
}

void Session::set_timeout(std::chrono::milliseconds timeout) {
    impl_->timeout = timeout;
}

}  // namespace http

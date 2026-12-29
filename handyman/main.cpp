#include <cstdlib>
#include <exception>
#include <iostream>

#include "network/http.hpp"

int main() {
    try {
        http::Session session("http://localhost:5000");

        http::Response page = session.get("/");
        std::cout << "HTTP " << page.status << "\n" << page.body << "\n";
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << "\n";
        return EXIT_FAILURE;
    }
}

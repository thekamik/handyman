# System libcurl (Arch: package "curl")
find_package(CURL REQUIRED)

add_library(network STATIC http.c buffer.c)

# Users write #include "network/http.h"
target_include_directories(network PUBLIC ${PROJECT_SOURCE_DIR})

# PRIVATE: curl is an implementation detail, its headers are not passed on to users
target_link_libraries(network PRIVATE CURL::libcurl)

if(BUILD_TESTING)
    add_executable(test_http tests/test_http.c)
    target_link_libraries(test_http PRIVATE network)
    add_test(NAME http COMMAND test_http)
    # The test exits with 77 when the test server is not running
    set_tests_properties(http PROPERTIES SKIP_RETURN_CODE 77)
endif()

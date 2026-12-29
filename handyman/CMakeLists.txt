cmake_minimum_required(VERSION 3.20)
project(handyman LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Lets editors (clangd, VS Code) find include paths
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# System libcurl (Arch: package "curl")
find_package(CURL REQUIRED)

add_executable(handyman main.c)
target_compile_options(handyman PRIVATE -Wall -Wextra)
target_link_libraries(handyman PRIVATE CURL::libcurl)

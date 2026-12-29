cmake_minimum_required(VERSION 3.20)
project(handyman LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Lets editors (clangd, VS Code) find include paths
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_compile_options(-Wall -Wextra)

# Enables ctest and the BUILD_TESTING option
include(CTest)

add_subdirectory(network)

add_executable(handyman main.c)
target_link_libraries(handyman PRIVATE network)

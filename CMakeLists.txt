cmake_minimum_required(VERSION 3.16)
project(multithreading_avance LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(multithreading_avance
    src/main.cpp
)

target_include_directories(multithreading_avance PRIVATE src)

if (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(multithreading_avance PRIVATE -Wall -Wextra -Wpedantic -Wconversion)
endif()

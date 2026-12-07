cmake_minimum_required(VERSION 3.20)

project(xmyrarm LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(xmyrarm
    src/main.cpp
)

# target_include_directories(xmyrarm PRIVATE include)

target_compile_options(xmyrarm PRIVATE 
    -Wall 
    -Wextra 
    -Wpedantics
)

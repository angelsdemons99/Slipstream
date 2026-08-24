cmake_minimum_required(VERSION 3.20)

project(Slipstream LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(slipstream src/main.cpp src/protocol.cpp)

target_compile_options(slipstream PRIVATE
  -Wall 
  -Wextra
  -Wpedantic
)

target_include_directories(slipstream PRIVATE include)



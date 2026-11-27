cmake_minimum_required(VERSION 3.25)
project(ob CXX)
set(CMAKE_CXX_STANDARD 20)
add_executable(ob
        main.cpp
        order.cpp
)
target_compile_options(
        ob PRIVATE -Wall -Wextra -Wshadow
)

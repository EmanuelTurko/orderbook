cmake_minimum_required(VERSION 3.25)
project(ob CXX)
set(CMAKE_CXX_STANDARD 20)
find_package(Boost 1.81 REQUIRED CONFIG COMPONENTS headers)


add_executable(ob
        src/main.cpp
        src/order.cpp
        src/order_book.cpp
        src/common.hpp
        src/addr_info.hpp
        src/line_buffer.hpp
)
target_link_libraries(ob PUBLIC Boost::headers)
target_compile_options(
        ob PRIVATE -Wall -Wextra -Wshadow
)

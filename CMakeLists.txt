cmake_minimum_required(VERSION 3.25)
project(ob CXX)
set(CMAKE_CXX_STANDARD 20)
find_package(Boost 1.81 REQUIRED CONFIG COMPONENTS headers)

add_library(ob_core src/order_book.cpp src/order.cpp src/protocol.cpp src/session.cpp)
target_include_directories(ob_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(ob_core PUBLIC Boost::headers)
target_compile_options(ob_core PRIVATE -Wall -Wextra -Wshadow)

add_executable(ob src/main.cpp)
target_link_libraries(ob PRIVATE ob_core)
target_compile_options(ob PRIVATE -Wall -Wextra -Wshadow)

include(FetchContent)
FetchContent_Declare(googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.17.0.zip)
FetchContent_MakeAvailable(googletest)

enable_testing()
add_executable(ob_tests tests/order_book_test.cpp)
target_link_libraries(ob_tests PRIVATE ob_core GTest::gtest_main)
include(GoogleTest)
gtest_discover_tests(ob_tests)

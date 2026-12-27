cmake_minimum_required(VERSION 3.25)
project(OB CXX)
set(CMAKE_CXX_STANDARD 20)
option(OB_TSAN "Build with ThreadSanitizer" OFF)
if(OB_TSAN)
    add_compile_options(-fsanitize=thread -g -O1)
    add_link_options(-fsanitize=thread)
endif()
find_package(Boost 1.81 REQUIRED CONFIG COMPONENTS headers)

add_library(OB_CORE src/order_book.cpp src/order.cpp src/protocol.cpp src/session.cpp)
target_include_directories(OB_CORE PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_options(OB_CORE PRIVATE -Wall -Wextra -Wshadow)

add_executable(OB src/main.cpp)
target_link_libraries(OB PRIVATE OB_CORE)
target_compile_options(OB PRIVATE -Wall -Wextra -Wshadow)

include(FetchContent)
FetchContent_Declare(googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.17.0.zip)
FetchContent_MakeAvailable(googletest)

enable_testing()
add_executable(OB_TESTS tests/order_book_test.cpp tests/protocol_test.cpp tests/stress_test.cpp)
target_link_libraries(OB_TESTS PRIVATE OB_CORE GTest::gtest_main)
include(GoogleTest)
gtest_discover_tests(OB_TESTS DISCOVERY_MODE PRE_TEST)


add_executable(OB_BENCH benchmark/benchmark.cpp)
target_link_libraries(OB_BENCH PRIVATE OB_CORE)
target_compile_options(OB_BENCH PRIVATE -Wall -Wextra -Wshadow)

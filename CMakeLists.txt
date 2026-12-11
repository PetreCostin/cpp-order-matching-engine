cmake_minimum_required(VERSION 3.20)
project(order_matching_engine LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(OB_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(OB_SANITIZE "Build with AddressSanitizer and UBSan" OFF)

add_library(orderbook src/OrderBook.cpp)
target_include_directories(orderbook PUBLIC include)

if(MSVC)
  target_compile_options(orderbook PUBLIC /W4)
else()
  target_compile_options(orderbook PUBLIC -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
  if(OB_WARNINGS_AS_ERRORS)
    target_compile_options(orderbook PUBLIC -Werror)
  endif()
  if(OB_SANITIZE)
    target_compile_options(orderbook PUBLIC -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(orderbook PUBLIC -fsanitize=address,undefined)
  endif()
endif()

add_executable(matching_engine src/main.cpp)
target_link_libraries(matching_engine PRIVATE orderbook)

add_executable(orderbook_benchmark bench/benchmark.cpp)
target_link_libraries(orderbook_benchmark PRIVATE orderbook)

enable_testing()
add_executable(orderbook_tests tests/test_orderbook.cpp)
target_link_libraries(orderbook_tests PRIVATE orderbook)
add_test(NAME orderbook_tests COMMAND orderbook_tests)

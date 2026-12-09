cmake_minimum_required(VERSION 3.20)
project(training_cache_demo LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(training_cache INTERFACE)
target_include_directories(training_cache INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/src)

add_executable(training_cache_demo src/main.cpp)
add_executable(training_cache_tests tests/tests.cpp)

foreach(target IN ITEMS training_cache_demo training_cache_tests)
  target_link_libraries(${target} PRIVATE training_cache)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /utf-8)
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
  endif()
endforeach()

enable_testing()
add_test(NAME training_cache_tests COMMAND training_cache_tests)

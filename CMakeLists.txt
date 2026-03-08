cmake_minimum_required(VERSION 3.20)

project(StreamGuard LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
  add_compile_options(/W4 /permissive-)
else()
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_library(streamguard
  src/ast.cpp
  src/engine.cpp
  src/errors.cpp
  src/lexer.cpp
  src/nfa.cpp
  src/parser.cpp
  src/rules.cpp
)

target_include_directories(streamguard PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

add_executable(streamguard_cli src/main.cpp)
set_target_properties(streamguard_cli PROPERTIES OUTPUT_NAME streamguard)
target_link_libraries(streamguard_cli PRIVATE streamguard)

add_executable(streamguard_tests tests/test_main.cpp)
target_link_libraries(streamguard_tests PRIVATE streamguard)

include(CTest)
enable_testing()
add_test(NAME streamguard_tests COMMAND streamguard_tests)


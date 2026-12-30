cmake_minimum_required(VERSION 3.20)

project(PFML VERSION 10.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(pfml
    src/main.cpp
    src/lexer/Lexer.cpp
    src/parser/Parser.cpp
    src/runtime/Runtime.cpp
    src/runtime/Builtins.cpp
    src/runtime/Foreign.cpp
    src/tooling/LanguageDefinition.cpp
)

target_include_directories(pfml PRIVATE src)

# A tree-walking interpreter needs a bigger stack on Windows for recursion.
if(MSVC)
    target_compile_options(pfml PRIVATE /W4 /EHsc /utf-8)
    target_link_options(pfml PRIVATE /STACK:16777216)
else()
    target_compile_options(pfml PRIVATE -Wall -Wextra -Wpedantic)
    if(MINGW)
        target_link_options(pfml PRIVATE -Wl,--stack,16777216)
    endif()
endif()

enable_testing()
add_test(NAME language COMMAND pfml ${CMAKE_SOURCE_DIR}/tests/test.pfml)

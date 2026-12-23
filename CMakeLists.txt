#
 # yasos - a compiler for yasos language
 # Copyright (c) 2025-2026 DameChocolateYa
 # Licensed under the BSD 3-Clause License.
 # See LICENSE file in the project root for full license text.
#

cmake_minimum_required(VERSION 3.10)

project(yasos)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(__DEBUG__ "" ON)
execute_process(
    COMMAND llvm-config --cmakedir
    OUTPUT_VARIABLE LLVM_CMAKE_DIR
    OUTPUT_STRIP_TRAILING_WHITESPACE
)

# Force CMake to use this path
set(LLVM_DIR "${LLVM_CMAKE_DIR}" CACHE PATH "Path to LLVMConfig.cmake")
find_package(LLVM REQUIRED CONFIG)

set(CMAKE_CXX_STANDARD 23)

#set(CMAKE_CXX_FLAGS "-no-pie -g -O0 -fsanitize=address -fsanitize=undefined -fno-omit-frame-pointer")

set(CMAKE_CXX_FLAGS "-no-pie -g -O0")

add_executable(yasos src/error.cc src/lexer.cc src/parser.cc src/filesys.cc src/generation.cc src/main.cc src/builtin_functions.cc)
target_include_directories(yasos PRIVATE ${LLVM_INCLUDE_DIRS})
target_link_libraries(yasos PRIVATE LLVM)

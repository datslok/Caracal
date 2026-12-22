cmake_minimum_required(VERSION 3.28)

# Caracal's own version, which caracal --version prints.
project(Caracal VERSION 0.1.0 LANGUAGES CXX)

# Plain C++23, no GNU extensions (CLAUDE.md, the compiler's C++).
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# No C++20 modules: without this, CMake scans every file for them, a step per file for nothing.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

include(tools/compilers_at_once.cmake)

# LLVM, the only outside code (CLAUDE.md rule 12), from MSYS2: one version, so every build uses the same one (rule 9).
# LLVM's package accepts a request only with its major and minor version: "23" alone is refused.
find_package(LLVM 23.1 REQUIRED CONFIG)
message(STATUS "LLVM ${LLVM_PACKAGE_VERSION} from ${LLVM_DIR}")
# lld, LLVM's linker, from the same MSYS2 LLVM; its package asks for that exact LLVM itself.
find_package(LLD REQUIRED CONFIG)

add_compile_options(-Wall -Wextra)

# The C++ library's own checks, in every build: an empty value read or a position past the end stops the compiler
# instead of going on with a wrong one (the user's choice, docs/design/building.md). Here, not in the preset, which a
# build folder set up before wouldn't read again.
add_compile_definitions(_GLIBCXX_ASSERTIONS)

# __FILE__ relative to the repo (tests/x.cpp, not the full path): short, clickable failure messages, and no folder
# names of this machine in the program (rule 7).
add_compile_options(-fmacro-prefix-map=${CMAKE_SOURCE_DIR}/=)

# Includes are written from the src root with the folder: #include "lex/token.h" (rule 10).
include_directories(src)

# Programs land at the top of the build folder: build/debug/caracal.exe.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

# The compiler's layers, lowest first (docs/LAYOUT.md).
add_subdirectory(src/base)
add_subdirectory(src/unicode)
add_subdirectory(src/runtime)
add_subdirectory(src/diagnostics)
add_subdirectory(src/source)
add_subdirectory(src/lex)
add_subdirectory(src/parse)
add_subdirectory(src/program)
add_subdirectory(src/check)
add_subdirectory(src/lower)
add_subdirectory(src/codegen)
add_subdirectory(src/pipeline)
add_subdirectory(src/driver)

# The tests (docs/architecture/testing.md).
add_subdirectory(tests)

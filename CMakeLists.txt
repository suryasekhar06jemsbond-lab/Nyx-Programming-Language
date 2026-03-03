cmake_minimum_required(VERSION 3.20.0)
project(NyxPrime VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Set paths for LLVM and MLIR (can be overridden with environment variables)
set(LLVM_DIR "${LLVM_DIR}" CACHE PATH "Path to LLVM cmake directory")
set(MLIR_DIR "${MLIR_DIR}" CACHE PATH "Path to MLIR cmake directory")

# Default to system paths if not specified
if(NOT LLVM_DIR)
    set(LLVM_DIR "/usr/lib/llvm-19/lib/cmake/llvm")
endif()
if(NOT MLIR_DIR)
    set(MLIR_DIR "/usr/lib/llvm-19/lib/cmake/mlir")
endif()

# Find LLVM and MLIR
find_package(MLIR REQUIRED CONFIG)
find_package(LLVM REQUIRED CONFIG)

message(STATUS "Found LLVM ${LLVM_PACKAGE_VERSION}")
message(STATUS "Using LLVMConfig.cmake in: ${LLVM_DIR}")
message(STATUS "Found MLIR ${MLIR_PACKAGE_VERSION}")
message(STATUS "Using MLIRConfig.cmake in: ${MLIR_DIR}")

# Add MLIR cmake module path BEFORE calling find_package
list(APPEND CMAKE_MODULE_PATH "${MLIR_DIR}")
include_directories(${LLVM_INCLUDE_DIRS})
include_directories(${MLIR_INCLUDE_DIRS})
add_definitions(${LLVM_DEFINITIONS})

# Header directories
include_directories(src/)

# Source files for NyxCore library
set(NYX_SOURCES
    src/nyx/lexer/lexer.cpp
    src/nyx/parser/parser.cpp
    src/nyx/sema/semantic_analyzer.cpp
    src/nyx/sema/symbol_table.cpp
    src/nyx/sema/borrow_checker.cpp
    src/nyx/sema/lifetime_checker.cpp
    src/nyx/sema/module_resolver.cpp
    src/nyx/types/type.cpp
    src/nyx/codegen/c_codegen.cpp
    src/nyx/codegen/mlir_codegen.cpp
    src/nyx/interpreter/interpreter.cpp
    src/nyx/interpreter/environment.cpp
    src/nyx/repl/repl.cpp
    src/frontend/namespace_resolver.cpp
    src/memory/region_allocator.cpp
    src/nyx/runtime/executor.cpp
    src/nyx/runtime/future.cpp
    src/nyx/runtime/task.cpp
)

# Create library for NyxPrime Compiler Core
add_library(NyxCore ${NYX_SOURCES})

# LLVM and MLIR component dependencies
llvm_map_components_to_libnames(llvm_libs support core irreader)

# Target Link Libraries
target_link_libraries(NyxCore
    PRIVATE
    ${llvm_libs}
    MLIRIR
    MLIRParser
    MLIRSupport
    MLIRTransforms
    MLIRLLVMDialect
    MLIRTargetLLVMIRExport
)

# Main Compiler Executable
add_executable(nyxc src/main.cpp)
target_link_libraries(nyxc PRIVATE NyxCore)

# REPL Executable
add_executable(nyx-repl src/nyx/repl/main.cpp)
target_link_libraries(nyx-repl PRIVATE NyxCore)

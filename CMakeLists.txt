cmake_minimum_required(VERSION 3.20)
project(AttoLang VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(ATTOLANG_ENABLE_LLVM "Link against system LLVM C++ API libraries when installed" OFF)
option(ATTOLANG_BUILD_TESTS "Build the AttoLang C++20 unit test suite" ON)

set(ATTOLANG_CORE_SOURCES
    compiler/lexer/lexer.cpp
    compiler/parser/parser.cpp
    compiler/semantic/semantic.cpp
    compiler/ir/ir.cpp
    compiler/optimizer/optimizer.cpp
    compiler/codegen/llvm_emitter.cpp
    compiler/codegen/llvm_api_backend.cpp
    compiler/codegen/cpp_emitter.cpp
    compiler/runtime/vm.cpp
)

add_library(attoc_core STATIC ${ATTOLANG_CORE_SOURCES})
target_include_directories(attoc_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/compiler)

if(MSVC)
    target_compile_options(attoc_core PRIVATE /W4)
else()
    target_compile_options(attoc_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(ATTOLANG_ENABLE_LLVM)
    find_package(LLVM REQUIRED CONFIG)
    message(STATUS "Found LLVM ${LLVM_PACKAGE_VERSION} in ${LLVM_DIR}")
    target_compile_definitions(attoc_core PUBLIC ATTOLANG_WITH_LLVM=1)
    target_include_directories(attoc_core PUBLIC ${LLVM_INCLUDE_DIRS})
    llvm_map_components_to_libnames(llvm_libs core support irreader passes target native)
    target_link_libraries(attoc_core PUBLIC ${llvm_libs})
endif()

add_executable(attoc compiler/cli/main.cpp)
target_link_libraries(attoc PRIVATE attoc_core)

if(ATTOLANG_BUILD_TESTS)
    enable_testing()
    add_executable(atto_tests tests/unit_tests.cpp)
    target_link_libraries(atto_tests PRIVATE attoc_core)
    add_test(NAME AttoLangUnitTests COMMAND atto_tests)
endif()

install(TARGETS attoc RUNTIME DESTINATION bin)

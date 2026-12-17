cmake_minimum_required(VERSION 3.22)

project(ArthurP LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# ---------------------------------------------------------------------------
# Options (see CMakePresets.json for the usual combinations)
# ---------------------------------------------------------------------------
set(ARTHURP_ARCH "native" CACHE STRING "Value passed to -march")
set(ARTHURP_OUTPUT_DIR "${CMAKE_CURRENT_SOURCE_DIR}" CACHE PATH "Directory the ArthurP binary is written to")
option(ARTHURP_ENABLE_LTO "Enable link-time optimisation" ON)
option(ARTHURP_BUILD_TESTS "Build the GoogleTest suites and register them with CTest" OFF)
option(ARTHURP_LONG_TESTS "Also build the long perft suite (minutes)" OFF)
option(ARTHURP_BUILD_BENCHMARKS "Build the Google Benchmark micro-benchmarks" OFF)
option(ARTHURP_SYSTEM_GTEST "Use an installed GoogleTest when one is found" ON)
option(ARTHURP_COVERAGE "Instrument the build for gcov/gcovr" OFF)
option(ARTHURP_PROFILING "Keep frame pointers and debug info for perf" OFF)
set(ARTHURP_SANITIZE "" CACHE STRING "Sanitizers to enable, e.g. address,undefined or thread")

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(ARTHURP_INSTRUMENTED OFF)
if(ARTHURP_COVERAGE OR ARTHURP_SANITIZE)
    set(ARTHURP_INSTRUMENTED ON)
endif()

if(ARTHURP_ENABLE_LTO AND NOT ARTHURP_INSTRUMENTED)
    include(CheckIPOSupported)
    check_ipo_supported(RESULT IPO_SUPPORTED OUTPUT IPO_ERROR)
    if(IPO_SUPPORTED)
        set(CMAKE_INTERPROCEDURAL_OPTIMIZATION ON)
    else()
        message(WARNING "LTO not supported: ${IPO_ERROR}")
    endif()
endif()

# ---------------------------------------------------------------------------
# Flags shared by the engine, the tests and the benchmarks
# ---------------------------------------------------------------------------
add_library(arthurp_options INTERFACE)
target_compile_options(arthurp_options INTERFACE
    -Wall
    -Wextra
    -Werror
    -march=${ARTHURP_ARCH}
)

if(ARTHURP_COVERAGE)
    target_compile_options(arthurp_options INTERFACE --coverage -O0 -g -fno-inline)
    target_link_options(arthurp_options INTERFACE --coverage)
elseif(ARTHURP_SANITIZE)
    target_compile_options(arthurp_options INTERFACE
        -fsanitize=${ARTHURP_SANITIZE}
        -fno-sanitize-recover=all
        -fno-omit-frame-pointer
        -O1
        -g
        # GCC reports false positives inside libstdc++ (std::regex, std::function) once instrumented
        $<$<CXX_COMPILER_ID:GNU>:-Wno-maybe-uninitialized>
    )
    target_link_options(arthurp_options INTERFACE -fsanitize=${ARTHURP_SANITIZE})
else()
    target_compile_options(arthurp_options INTERFACE $<$<NOT:$<CONFIG:Debug>>:-O3>)
endif()

if(ARTHURP_PROFILING)
    target_compile_options(arthurp_options INTERFACE -g -fno-omit-frame-pointer -mno-omit-leaf-frame-pointer)
endif()

# ---------------------------------------------------------------------------
# Engine
# ---------------------------------------------------------------------------
file(GLOB_RECURSE SRC_FILES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
)
set(LIB_SOURCES ${SRC_FILES})
list(FILTER LIB_SOURCES EXCLUDE REGEX ".*/main\\.cpp$")

add_library(core STATIC ${LIB_SOURCES})
target_include_directories(core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_link_libraries(core PUBLIC arthurp_options)

add_executable(${PROJECT_NAME} src/main.cpp)
target_link_libraries(${PROJECT_NAME}
    PRIVATE core
)
# ASan/TSan cannot work with a fully static binary
if((CMAKE_SYSTEM_NAME STREQUAL "Linux" OR MINGW) AND NOT ARTHURP_SANITIZE)
    target_link_options(${PROJECT_NAME} PRIVATE -static)
endif()
set_target_properties(${PROJECT_NAME} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${ARTHURP_OUTPUT_DIR}
)

# ---------------------------------------------------------------------------
# Tests and benchmarks
# ---------------------------------------------------------------------------
if(ARTHURP_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(ARTHURP_BUILD_BENCHMARKS)
    add_subdirectory(bench)
endif()

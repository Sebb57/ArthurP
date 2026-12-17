# ---------------------------------------------------------------------------
# GoogleTest: the installed one if any, otherwise a pinned release
# ---------------------------------------------------------------------------
if(ARTHURP_SYSTEM_GTEST)
    find_package(GTest 1.14 CONFIG QUIET)
endif()
if(GTest_FOUND)
    message(STATUS "GoogleTest: installed ${GTest_VERSION}")
else()
    include(FetchContent)
    FetchContent_Declare(googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.17.0.tar.gz
        URL_HASH SHA256=65fab701d9829d38cb77c14acdc431d2108bfdbf8979e40eb8ae567edf10b27c
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        SYSTEM
    )
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    set(BUILD_GMOCK ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)
    message(STATUS "GoogleTest: fetched v1.17.0")
endif()
include(GoogleTest)

# ---------------------------------------------------------------------------
# Shared helpers (FEN tools, random positions, stream capture, EPD reader)
# ---------------------------------------------------------------------------
add_library(arthurp_test_support STATIC
    support/TestUtils.cpp
    support/Epd.cpp
)
target_include_directories(arthurp_test_support PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/support)
target_link_libraries(arthurp_test_support PUBLIC core GTest::gtest GTest::gmock)
target_compile_definitions(arthurp_test_support PUBLIC
    ARTHURP_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data"
)

set(ARTHURP_TEST_TIMEOUT 120)

# ---------------------------------------------------------------------------
# unit: one module at a time, in-process, fast
# ---------------------------------------------------------------------------
add_executable(ArthurP_tests
    unit/TypesTest.cpp
    unit/AttacksTest.cpp
    unit/BitboardTest.cpp
    unit/MoveGeneratorTest.cpp
    unit/PerftFunctionTest.cpp
    unit/EvalTest.cpp
    unit/TimeManagerTest.cpp
    unit/SearchTest.cpp
    unit/EngineTest.cpp
    unit/BenchTest.cpp
    unit/LoggerTest.cpp
    unit/HelpersTest.cpp
    unit/PropertyTest.cpp
)
target_link_libraries(ArthurP_tests PRIVATE arthurp_test_support GTest::gtest_main)
gtest_discover_tests(ArthurP_tests
    TEST_PREFIX "unit."
    PROPERTIES LABELS "unit" TIMEOUT ${ARTHURP_TEST_TIMEOUT}
    DISCOVERY_TIMEOUT 60
)

# ---------------------------------------------------------------------------
# perft: move generator against node counts verified with Stockfish
# ---------------------------------------------------------------------------
add_executable(ArthurP_perft_tests perft/PerftSuiteTest.cpp)
target_link_libraries(ArthurP_perft_tests PRIVATE arthurp_test_support GTest::gtest_main)
gtest_discover_tests(ArthurP_perft_tests
    TEST_PREFIX "perft."
    PROPERTIES LABELS "perft" TIMEOUT ${ARTHURP_TEST_TIMEOUT}
    DISCOVERY_TIMEOUT 60
)

if(ARTHURP_LONG_TESTS)
    add_executable(ArthurP_perft_long perft/PerftSuiteTest.cpp)
    target_link_libraries(ArthurP_perft_long PRIVATE arthurp_test_support GTest::gtest_main)
    target_compile_definitions(ArthurP_perft_long PRIVATE ARTHURP_PERFT_LONG=1)
    gtest_discover_tests(ArthurP_perft_long
        TEST_PREFIX "long."
        PROPERTIES LABELS "long" TIMEOUT 1800
        DISCOVERY_TIMEOUT 60
    )
endif()

# ---------------------------------------------------------------------------
# uci: the UCI protocol in-process (threads, stop, quit, output format)
# ---------------------------------------------------------------------------
add_executable(ArthurP_uci_tests
    uci/UciTest.cpp
    uci/ProtocolTest.cpp
)
target_link_libraries(ArthurP_uci_tests PRIVATE arthurp_test_support GTest::gtest_main)
gtest_discover_tests(ArthurP_uci_tests
    TEST_PREFIX "uci."
    PROPERTIES LABELS "uci" TIMEOUT ${ARTHURP_TEST_TIMEOUT}
    DISCOVERY_TIMEOUT 60
)

# ---------------------------------------------------------------------------
# integration: the real ArthurP binary driven through its stdin/stdout
# ---------------------------------------------------------------------------
find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
    set(UCI_SCRIPT ${CMAKE_CURRENT_SOURCE_DIR}/integration/uci_integration.py)
    execute_process(
        COMMAND ${Python3_EXECUTABLE} ${UCI_SCRIPT} --list
        OUTPUT_VARIABLE UCI_SCENARIOS
        OUTPUT_STRIP_TRAILING_WHITESPACE
        COMMAND_ERROR_IS_FATAL ANY
    )
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${UCI_SCRIPT})
    string(REPLACE "\n" ";" UCI_SCENARIOS "${UCI_SCENARIOS}")
    foreach(scenario IN LISTS UCI_SCENARIOS)
        add_test(NAME integration.${scenario}
            COMMAND ${Python3_EXECUTABLE} ${UCI_SCRIPT} --engine $<TARGET_FILE:ArthurP> --scenario ${scenario}
        )
        set_tests_properties(integration.${scenario} PROPERTIES LABELS "integration" TIMEOUT 120)
    endforeach()
else()
    message(WARNING "Python 3 not found: the UCI integration tests are skipped")
endif()

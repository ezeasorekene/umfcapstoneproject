cmake_minimum_required(VERSION 3.16)

project(fim_tds
    VERSION 0.3.0
    DESCRIPTION "File Integrity Monitoring and Tampering Detection System"
    LANGUAGES CXX
)

# --- Language standard -------------------------------------------------------
set(CMAKE_CXX_STANDARD 17)          # std::filesystem requires C++17
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# --- Optional dependencies ---------------------------------------------------
# OpenSSL provides the production SHA-256 implementation. When it is not
# found, the build falls back to a clearly-marked placeholder hash so the
# application still compiles and runs everywhere.
find_package(OpenSSL QUIET)

# SQLite3 provides the persistent baseline store. When it is not found, an
# in-memory placeholder store is used instead.
find_path(SQLITE3_INCLUDE_DIR NAMES sqlite3.h)
find_library(SQLITE3_LIBRARY NAMES sqlite3)

# std::thread for the periodic scan scheduler.
find_package(Threads REQUIRED)

# --- Core library (everything except the entry point) ------------------------
add_library(fim_core STATIC
    src/file_record.cpp
    src/hash_algorithm.cpp
    src/sha256_engine.cpp
    src/fnv1a_engine.cpp
    src/baseline_store.cpp
    src/sqlite_store.cpp
    src/memory_store.cpp
    src/scanner.cpp
    src/audit_logger.cpp
    src/scheduler.cpp
    src/report_generator.cpp
)
target_include_directories(fim_core PUBLIC include)

if(OpenSSL_FOUND)
    target_link_libraries(fim_core PUBLIC OpenSSL::Crypto)
    target_compile_definitions(fim_core PUBLIC FIM_HAS_OPENSSL)
    message(STATUS "OpenSSL found: using SHA-256 via EVP")
else()
    message(WARNING "OpenSSL not found: using placeholder hash (NOT secure)")
endif()

if(SQLITE3_INCLUDE_DIR AND SQLITE3_LIBRARY)
    target_include_directories(fim_core PUBLIC ${SQLITE3_INCLUDE_DIR})
    target_link_libraries(fim_core PUBLIC ${SQLITE3_LIBRARY})
    target_compile_definitions(fim_core PUBLIC FIM_HAS_SQLITE)
    message(STATUS "SQLite3 found: using persistent baseline store")
else()
    message(WARNING "SQLite3 not found: using in-memory baseline store")
endif()

# --- Application -------------------------------------------------------------
add_executable(fim src/main.cpp)
target_link_libraries(fim PRIVATE fim_core Threads::Threads)

# --- Tests -------------------------------------------------------------------
enable_testing()
add_executable(fim_smoke_test tests/smoke_test.cpp)
target_link_libraries(fim_smoke_test PRIVATE fim_core Threads::Threads)
add_test(NAME smoke COMMAND fim_smoke_test)

# Per-class unit tests of the core logic (hashing, stores, scanner, logging,
# reporting, timestamp helpers).
add_executable(fim_unit_tests tests/unit_tests.cpp)
target_link_libraries(fim_unit_tests PRIVATE fim_core Threads::Threads)
add_test(NAME unit COMMAND fim_unit_tests)

# End-to-end integration test: drives the compiled fim binary through one
# complete user flow (register -> tamper -> scan -> re-baseline -> report ->
# unmonitor) using a small Python driver.
find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    add_test(NAME end_to_end
             COMMAND ${Python3_EXECUTABLE}
                     ${CMAKE_SOURCE_DIR}/tests/end_to_end.py
                     $<TARGET_FILE:fim>)
else()
    message(WARNING "Python3 not found: skipping the end-to-end test")
endif()

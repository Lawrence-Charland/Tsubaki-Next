# SPDX-License-Identifier: GPL-2.0-only
# Copyright (C) 2026 Lawrence Charland

cmake_minimum_required(VERSION 3.13...3.21)

project(Tsubaki-Next VERSION 3.2.1 LANGUAGES CXX)

# ---- C++ standard -----------------------------------------------------------

# C++20 by default, which brings std::osyncstream. C++17 is the floor: it builds
# with the hand-written one instead (see include/inquiries.hpp).
if(NOT DEFINED CMAKE_CXX_STANDARD)
    set(CMAKE_CXX_STANDARD 20)
endif()
set(_tsubaki_cxx_supported 17 20 23 26)
if(NOT CMAKE_CXX_STANDARD IN_LIST _tsubaki_cxx_supported)
    message(FATAL_ERROR
        "Tsubaki-Next needs C++17 or newer, but CMAKE_CXX_STANDARD="
        "${CMAKE_CXX_STANDARD}")
else()
message(STATUS "Standard: C++" ${CMAKE_CXX_STANDARD})
endif()
unset(_tsubaki_cxx_supported)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(GNUInstallDirs)

# ---- Options ----------------------------------------------------------------

option(TSUBAKI_NOSSL "Build without OpenSSL" OFF)
option(TSUBAKI_NOMAC
       "Define TSUBAKI_NOMAC even with OpenSSL 3.0 or newer" OFF)
option(TSUBAKI_BETA "Enable experimental features" OFF)

string(ASCII 27 Esc)

if(TSUBAKI_NOSSL)
message(STATUS "Build option TSUBAKI_NOSSL: Will build without OpenSSL")
endif()
if(TSUBAKI_NOMAC AND NOT TSUBAKI_NOSSL)
message(STATUS "Build option TSUBAKI_NOMAC: Will build without OpenSSL MAC")
elseif(TSUBAKI_NOMAC AND TSUBAKI_NOSSL)
message(WARNING "Build option TSUBAKI_NOMAC: is redundant under TSUBAKI_NOSSL")
endif()
if(TSUBAKI_BETA)
message(STATUS "Build option TSUBAKI_BETA: Will enable the experimental features")
endif()

message(STATUS "Building for ${CMAKE_SYSTEM_NAME} "
               "(${CMAKE_SYSTEM_PROCESSOR}, ${CMAKE_CXX_COMPILER_ID}) ...")

# ---- Dependencies -----------------------------------------------------------
#
# The few POSIX dependencies sit behind `_WIN32` branches: dlfcn.h becomes
# LoadLibrary/GetProcAddress, unistd.h and fcntl.h become _open/_read/_close,
# pthread.h is only used by std::thread, and sys/ioctl.h becomes
# GetConsoleScreenBufferInfo. Linux, macOS, the BSDs, illumos, Solaris and
# Cygwin take the POSIX path; native Windows takes the other one.

# OpenSSL
if(NOT TSUBAKI_NOSSL)
    # Homebrew keeps OpenSSL outside the default search path on macOS.
    if(APPLE AND NOT DEFINED OPENSSL_ROOT_DIR)
        foreach(_keg "/opt/homebrew/opt/openssl@3" "/usr/local/opt/openssl@3")
            if(EXISTS "${_keg}/include/openssl/evp.h")
                set(OPENSSL_ROOT_DIR "${_keg}")
                break()
            endif()
        endforeach()
    endif()

    # No version floor: below 3.0 the <openssl/core_names.h> and EVP_MAC paths
    # are expected to be compiled out behind TSUBAKI_NOMAC, injected below.
    find_package(OpenSSL REQUIRED)

    # FindOpenSSL derives OPENSSL_VERSION from OPENSSL_VERSION_NUMBER, which
    # LibreSSL pins to 0x20000000 and reports as "2.0.0"; the header is the
    # only place that names LibreSSL.
    file(STRINGS "${OPENSSL_INCLUDE_DIR}/openssl/opensslv.h" _tsubaki_libressl
         REGEX "^#[\t ]*define[\t ]+LIBRESSL_VERSION_NUMBER")
    if(_tsubaki_libressl)
        message(FATAL_ERROR
            "LibreSSL provides no EVP_MAC; install OpenSSL 3.0 or newer and "
            "point OPENSSL_ROOT_DIR at it.")
    endif()
    unset(_tsubaki_libressl)

    # Before 3.18 FindOpenSSL cannot parse 3.0+'s OPENSSL_VERSION_NUMBER, which
    # is an expression rather than a literal, so an empty version would
    # silently take the NOMAC path on a modern OpenSSL.
    if(NOT OPENSSL_VERSION AND NOT TSUBAKI_NOMAC)
        message(FATAL_ERROR
            "FindOpenSSL reported no version; reading OpenSSL 3.0+ needs CMake "
            "3.18 or newer. Set TSUBAKI_NOMAC=ON to build "
            "without the keyed algorithms.")
    endif()
    message(STATUS "Dependency:\n"
        "       OpenSSL include:    " ${OPENSSL_INCLUDE_DIR} "\n"
        "       OpenSSL lib:        " ${OPENSSL_CRYPTO_LIBRARY} "\n"
        "                           " ${OPENSSL_SSL_LIBRARY})
endif()

# Threads
set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)
if(CMAKE_THREAD_LIBS_INIT)
    set(_tsubaki_threads "${CMAKE_THREAD_LIBS_INIT}")
else()
    set(_tsubaki_threads "in libc")
endif()
message(STATUS "Dependency:\n"
    "       Threads:            " ${_tsubaki_threads})
unset(_tsubaki_threads)

# LC-ArgParser
#
# A submodule, so a recursive clone is the only setup step. Its source is
# compiled into tsubaki directly rather than linked as a library.
set(LC_ARGPARSER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/external/LC-ArgParser")
if(NOT EXISTS "${LC_ARGPARSER_DIR}/src/argparser.cpp")
    message(FATAL_ERROR
        "Dependency: ./external/LC-ArgParser is not populated; run `git submodule update --init`.")
else()
message(STATUS "Dependency:\n"
    "       LC-ArgParser:       ./external/LC-ArgParser")
endif()

# ---- Provenance for `tsubaki -V` --------------------------------------------

# A staged source tree has no .git, and the machine that builds the release
# may have no git at all, so the build scripts pass the values in.
set(TSUBAKI_GIT_COMMIT "unknown" CACHE STRING "commit reported by `tsubaki -V`")
set(TSUBAKI_GIT_BRANCH "unknown" CACHE STRING "branch reported by `tsubaki -V`")

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/.git")
    # Both values are only knowable while configure runs, so make configure run
    # again once the commit or the index moves; otherwise a build keeps printing
    # whatever the first configure saw.
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/.git/HEAD"
        "${CMAKE_CURRENT_SOURCE_DIR}/.git/index")
endif()

find_package(Git QUIET)
if(GIT_FOUND AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/.git")
    if(TSUBAKI_GIT_COMMIT STREQUAL "unknown")
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" rev-parse --short=12 HEAD
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
            OUTPUT_VARIABLE _tsubaki_sha
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET)
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" status --porcelain --untracked-files=no
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
            OUTPUT_VARIABLE _tsubaki_dirty
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET)
        if(NOT "${_tsubaki_sha}" STREQUAL "")
            set(TSUBAKI_GIT_COMMIT "${_tsubaki_sha}")
            if(NOT "${_tsubaki_dirty}" STREQUAL "")
                string(APPEND TSUBAKI_GIT_COMMIT "-dirty")
            endif()
        endif()
    endif()
    if(TSUBAKI_GIT_BRANCH STREQUAL "unknown")
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" rev-parse --abbrev-ref HEAD
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
            OUTPUT_VARIABLE _tsubaki_branch
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET)
        if("${_tsubaki_branch}" STREQUAL "HEAD")
            set(_tsubaki_branch "detached")
        endif()
        if(NOT "${_tsubaki_branch}" STREQUAL "")
            set(TSUBAKI_GIT_BRANCH "${_tsubaki_branch}")
        endif()
    endif()
endif()
message(STATUS "Provenance: commit ${TSUBAKI_GIT_COMMIT}, "
               "branch ${TSUBAKI_GIT_BRANCH}")

if(TSUBAKI_GIT_BRANCH STREQUAL "main" AND TSUBAKI_BETA)
message(FATAL_ERROR "Build option TSUBAKI_BETA: Experimental features are not allowed to be enabled in main branch.")
endif()

# ---- tsubaki_core -----------------------------------------------------------
#
# The program without its entry point; main.cpp calls tsubaki_entrance() from it.

add_library(tsubaki_core OBJECT
    src/base/cmdline.cpp
    src/interface/entrance.cpp
    src/support/logger.cpp
    src/support/utilities.cpp

    src/abstraction/basic_taskstream.cpp
    src/support/cached_taskstream.cpp
    src/support/dirscanner.cpp
    src/abstraction/fanin_taskstream.cpp
    src/support/listscanner.cpp

    src/base/checksum.cpp
    src/abstraction/checksum_api.cpp
    src/base/worker.cpp

    src/abstraction/dpframework.cpp

    src/interface/completion.cpp
    src/diagnosis/help.cpp
    src/diagnosis/version.cpp

    src/diagnosis/algo_info.cpp
    src/interface/cmp.cpp
    src/interface/sum.cpp
    src/interface/verify.cpp

    src/support/token_pool.cpp

    ${LC_ARGPARSER_DIR}/src/argparser.cpp
    ${LC_ARGPARSER_DIR}/src/ap_script.cpp)

set_target_properties(tsubaki_core PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_compile_definitions(tsubaki_core PUBLIC TSUBAKI_VERSION="${PROJECT_VERSION}")

# EVP_MAC and <openssl/core_names.h> arrived in 3.0. The option forces the same
# path on a newer OpenSSL, so linux-gcc-nomac-debug can exercise it anywhere.
set(_tsubaki_nomac OFF)
if(TSUBAKI_NOSSL)
    target_compile_definitions(tsubaki_core PUBLIC TSUBAKI_NOSSL)
elseif(OPENSSL_VERSION VERSION_LESS 3 OR TSUBAKI_NOMAC)
    set(_tsubaki_nomac ON)
    target_compile_definitions(tsubaki_core PUBLIC TSUBAKI_NOMAC)
endif()

if(TSUBAKI_BETA)
    target_compile_definitions(tsubaki_core PUBLIC TSUBAKI_BETA)
endif()

# Only version.cpp reads these, so they stay off the target: a new commit then
# recompiles that file and relinks, not every translation unit.
set_source_files_properties(src/diagnosis/version.cpp PROPERTIES
    COMPILE_DEFINITIONS
    "TSUBAKI_GIT_COMMIT=\"${TSUBAKI_GIT_COMMIT}\";TSUBAKI_GIT_BRANCH=\"${TSUBAKI_GIT_BRANCH}\"")

target_include_directories(tsubaki_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${LC_ARGPARSER_DIR}/include)

# ${CMAKE_DL_LIBS} is empty where dlopen lives in libc (macOS, the BSDs) and
# resolves to dl where it is a separate library (glibc, illumos, Cygwin).
target_link_libraries(tsubaki_core PUBLIC
    Threads::Threads
    ${CMAKE_DL_LIBS})
if(NOT TSUBAKI_NOSSL)
    target_link_libraries(tsubaki_core PUBLIC OpenSSL::Crypto)
    if(WIN32)
        # A static OpenSSL drags these in; nothing in tsubaki calls them
        # directly.
        target_link_libraries(tsubaki_core PUBLIC ws2_32 crypt32 bcrypt)
    endif()
endif()

# ---- tsubaki ----------------------------------------------------------------

add_executable(tsubaki src/interface/main.cpp)

target_link_libraries(tsubaki PRIVATE tsubaki_core)

if(WIN32 AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    # The entry point is wmain, so argv arrives as UTF-16; MinGW has to be told.
    target_link_options(tsubaki PRIVATE -municode)
endif()

# ---- tsubaki-tests ----------------------------------------------------------

# On by default through include(CTest); pass -DBUILD_TESTING=OFF to build the
# single release binary only. The tests use GoogleTest from the
# ./external/googletest submodule and reproc from ./external/reproc, compiled
# directly into the test binary. A TSUBAKI_NOSSL build has neither the built-in
# algorithms nor the OpenSSL the suites compare against, so the target is left
# out instead of guarding every case on the macro.

include(CTest)

if(TSUBAKI_NOSSL)
    message(STATUS "Tests: tsubaki-tests is not built (TSUBAKI_NOSSL)")
elseif(TSUBAKI_BETA)
    message(STATUS "Tests: tsubaki-tests is not built (TSUBAKI_BETA)")
elseif(BUILD_TESTING)
    set(GOOGLETEST_DIR "${CMAKE_CURRENT_SOURCE_DIR}/external/googletest")
    set(REPROC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/external/reproc")
    if(NOT EXISTS "${GOOGLETEST_DIR}/googletest/src/gtest-all.cc")
        message(FATAL_ERROR
            "Dependency: ./external/googletest is not populated; run `git submodule update --init`.")
    endif()
    if(NOT EXISTS "${REPROC_DIR}/CMakeLists.txt")
        message(FATAL_ERROR
            "Dependency: ./external/reproc is not populated; run `git submodule update --init`.")
    endif()
    message(STATUS "Dependency:\n"
        "       GoogleTest:         ./external/googletest\n"
        "       reproc:             ./external/reproc")

    set(REPROC_DEVELOP OFF CACHE BOOL "" FORCE)
    set(REPROC_INSTALL OFF CACHE BOOL "" FORCE)
    set(REPROC++ ON CACHE BOOL "" FORCE)
    add_subdirectory(${REPROC_DIR} "${CMAKE_CURRENT_BINARY_DIR}/external/reproc"
                     EXCLUDE_FROM_ALL)

    add_executable(tsubaki-tests
        ${GOOGLETEST_DIR}/googletest/src/gtest-all.cc

        tests/src/test_main.cpp
        tests/src/test_harness.cpp
        tests/src/test_utilities.cpp

        tests/src/general/test_support.cpp
        tests/src/general/test_sum.cpp
        tests/src/general/test_commands.cpp
        tests/src/general/test_specials.cpp
        tests/src/general/test_verify.cpp
        tests/src/general/test_cmp.cpp
        tests/src/general/test_manifest.cpp
        tests/src/general/test_usage.cpp
        tests/src/general/test_dpf.cpp

        tests/src/abi/test_support.cpp
        tests/src/abi/test_loading.cpp
        tests/src/abi/test_arguments.cpp
        tests/src/abi/test_digests.cpp

        tests/src/test_differential.cpp)

    target_link_libraries(tsubaki-tests PRIVATE reproc++ OpenSSL::Crypto)
    if(WIN32)
        target_link_libraries(tsubaki-tests PRIVATE ws2_32 crypt32 bcrypt)
    endif()
    target_include_directories(tsubaki-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/include
        ${GOOGLETEST_DIR}/googletest/include
        ${GOOGLETEST_DIR}/googletest)

    set(TSUBAKI_ABI_FIXTURE_DIR
        "${CMAKE_CURRENT_BINARY_DIR}/tests/fixtures/abi")
    set(TSUBAKI_ABI_FIXTURES
        plain alt unkeyed_false laxness keyed keyed_no_check shadow old_abi
        dupe_a dupe_b info args_false args_no_script args_no_take args_bad
        args_null_script args_reject args fails wide)
    set(TSUBAKI_ABI_FIXTURE_TARGETS)
    foreach(_fixture IN LISTS TSUBAKI_ABI_FIXTURES)
        set(_target "tsubaki-fixture-${_fixture}")
        add_library(${_target} MODULE "tests/fixtures/abi/${_fixture}.cpp")
        target_include_directories(${_target} PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/include
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/abi)
        set_target_properties(${_target} PROPERTIES
            PREFIX ""
            OUTPUT_NAME "${_fixture}"
            LIBRARY_OUTPUT_DIRECTORY "${TSUBAKI_ABI_FIXTURE_DIR}"
            RUNTIME_OUTPUT_DIRECTORY "${TSUBAKI_ABI_FIXTURE_DIR}")
        if(WIN32 AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
            target_link_options(${_target} PRIVATE -static)
        endif()
        list(APPEND TSUBAKI_ABI_FIXTURE_TARGETS ${_target})
    endforeach()
    add_dependencies(tsubaki-tests tsubaki ${TSUBAKI_ABI_FIXTURE_TARGETS})

    target_compile_definitions(tsubaki-tests PRIVATE
        TSUBAKI_BIN="$<TARGET_FILE:tsubaki>"
        TSUBAKI_ABI_FIXTURE_DIR="${TSUBAKI_ABI_FIXTURE_DIR}")
    if(_tsubaki_nomac)
        target_compile_definitions(tsubaki-tests PRIVATE TSUBAKI_NOMAC)
    endif()

    add_test(NAME general COMMAND tsubaki-tests general)
    add_test(NAME abi COMMAND tsubaki-tests abi)
    add_test(NAME differential COMMAND tsubaki-tests differential)
    # 2 means nothing could be compared, not that a comparison failed.
    set_tests_properties(differential PROPERTIES SKIP_RETURN_CODE 2)
endif()

# ---- Man page ---------------------------------------------------------------

# Rendered from the English usage document so the page cannot drift from it.
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
    message(STATUS "Dependency:\n"
        "       Python 3:           " ${Python3_EXECUTABLE})
    set(TSUBAKI_MANPAGE "${CMAKE_CURRENT_BINARY_DIR}/tsubaki.1")
    add_custom_command(
        OUTPUT "${TSUBAKI_MANPAGE}"
        COMMAND Python3::Interpreter
                "${CMAKE_CURRENT_SOURCE_DIR}/tools/gen-manpage.py"
                --input "${CMAKE_CURRENT_SOURCE_DIR}/docs/USAGE.md"
                --output "${TSUBAKI_MANPAGE}"
                --version "${PROJECT_VERSION}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/docs/USAGE.md"
                "${CMAKE_CURRENT_SOURCE_DIR}/tools/gen-manpage.py"
        COMMENT "Generating tsubaki.1"
        VERBATIM)
    add_custom_target(manpage ALL DEPENDS "${TSUBAKI_MANPAGE}")

    install(FILES "${TSUBAKI_MANPAGE}"
            DESTINATION "${CMAKE_INSTALL_MANDIR}/man1")
else()
    message(WARNING "Python 3 not found: no man page target")
endif()

# ---- Install ----------------------------------------------------------------

install(TARGETS tsubaki RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")

install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/completion/tsubaki-completion.bash"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/bash-completion/completions"
        RENAME tsubaki)
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/completion/tsubaki-completion.zsh"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/zsh/site-functions"
        RENAME _tsubaki)

# This CMake script is partially assisted by DeepSeek.

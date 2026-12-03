# SPDX-License-Identifier: GPL-2.0-only
# Copyright (C) 2026 Lawrence Charland

cmake_minimum_required(VERSION 3.10...3.28)

project(Tsubaki-Next VERSION 2.3.4 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(GNUInstallDirs)

# The few POSIX dependencies sit behind `_WIN32` branches: dlfcn.h becomes
# LoadLibrary/GetProcAddress, unistd.h and fcntl.h become _open/_read/_close,
# pthread.h is only used by std::thread, and sys/ioctl.h becomes
# GetConsoleScreenBufferInfo. Linux, macOS, the BSDs, illumos, Solaris and
# Cygwin take the POSIX path; native Windows takes the other one.

# ---- OpenSSL ----------------------------------------------------------------

# Homebrew keeps OpenSSL outside the default search path on macOS.
if(APPLE AND NOT DEFINED OPENSSL_ROOT_DIR)
    foreach(_keg "/opt/homebrew/opt/openssl@3" "/usr/local/opt/openssl@3")
        if(EXISTS "${_keg}/include/openssl/evp.h")
            set(OPENSSL_ROOT_DIR "${_keg}")
            break()
        endif()
    endforeach()
endif()

# <openssl/core_names.h> and EVP_MAC are used unconditionally, so headers and
# library must both be 3.0 or newer.
find_package(OpenSSL 3.0 REQUIRED)

# FindOpenSSL reports LibreSSL's own version number, which also starts with 3,
# but LibreSSL has no EVP_MAC and no core_names.h.
if(OPENSSL_VERSION MATCHES "LibreSSL")
    message(FATAL_ERROR
        "LibreSSL (${OPENSSL_VERSION}) provides no EVP_MAC; install OpenSSL "
        "3.0 or newer and point OPENSSL_ROOT_DIR at it.")
endif()

set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)

message(STATUS "Tsubaki-Next: building for ${CMAKE_SYSTEM_NAME} "
               "(${CMAKE_SYSTEM_PROCESSOR}, ${CMAKE_CXX_COMPILER_ID})")

# ---- LC-ArgParser -----------------------------------------------------------

# Fetched at configure time. SOURCE_SUBDIR names a directory that does not
# exist, so the library is populated but not added as a subproject; its source
# is compiled into tsubaki directly.
include(FetchContent)
FetchContent_Declare(
    LC-ArgParser
    GIT_REPOSITORY https://github.com/Lawrence-Charland/LC-ArgParser.git
    GIT_TAG 3352db32865892bc6f2ed13ac33888952c0c5aa7
    SOURCE_SUBDIR _build-from-source)
FetchContent_MakeAvailable(LC-ArgParser)

# ---- provenance for `tsubaki -V` --------------------------------------------

# A staged source tree has no .git, and the machine that builds the release
# may have no git at all, so the build scripts pass the hash in.
set(TSUBAKI_GIT_COMMIT "unknown" CACHE STRING "commit reported by `tsubaki -V`")
if(TSUBAKI_GIT_COMMIT STREQUAL "unknown")
    find_package(Git QUIET)
    if(GIT_FOUND AND EXISTS "${CMAKE_SOURCE_DIR}/.git")
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" rev-parse --short=12 HEAD
            WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
            OUTPUT_VARIABLE _tsubaki_sha
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET)
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" status --porcelain --untracked-files=no
            WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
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
endif()

# ---- tsubaki_core -----------------------------------------------------------
#
# The program without its entry point, so the suites link the same objects and
# call tsubaki_entrance() themselves.

add_library(tsubaki_core OBJECT
    src/common/entrance.cpp
    src/common/utilities.cpp

    src/stream/basic_taskstream.cpp
    src/stream/cached_taskstream.cpp
    src/stream/fanin_taskstream.cpp
    src/stream/dirscanner.cpp
    src/stream/listscanner.cpp

    src/checksum/checksum.cpp
    src/checksum/checksum_api.cpp
    src/checksum/worker.cpp

    src/provider/dpframework.cpp

    src/inquirement/help.cpp
    src/inquirement/version.cpp
    src/inquirement/completion.cpp

    src/controller/sum.cpp
    src/controller/verify.cpp
    src/controller/cmp.cpp
    src/controller/algo_info.cpp

    ${lc-argparser_SOURCE_DIR}/src/argparser.cpp
    ${lc-argparser_SOURCE_DIR}/src/ap_script.cpp)

set_target_properties(tsubaki_core PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_compile_definitions(tsubaki_core PUBLIC TSUBAKI_VERSION="${PROJECT_VERSION}")

# Only version.cpp reads the commit, so it stays off the target: otherwise a new
# head recompiles every translation unit that links against tsubaki_core.
set_source_files_properties(src/inquirement/version.cpp PROPERTIES
    COMPILE_DEFINITIONS "TSUBAKI_GIT_COMMIT=\"${TSUBAKI_GIT_COMMIT}\"")

target_include_directories(tsubaki_core PUBLIC
    ${CMAKE_SOURCE_DIR}/include
    ${lc-argparser_SOURCE_DIR}/include)

# ${CMAKE_DL_LIBS} is empty where dlopen lives in libc (macOS, the BSDs) and
# resolves to dl where it is a separate library (glibc, illumos, Cygwin).
target_link_libraries(tsubaki_core PUBLIC
    OpenSSL::Crypto
    Threads::Threads
    ${CMAKE_DL_LIBS})

if(WIN32)
    # A static OpenSSL drags these in; nothing in tsubaki calls them directly.
    target_link_libraries(tsubaki_core PUBLIC ws2_32 crypt32 bcrypt)
endif()

# ---- tsubaki ----------------------------------------------------------------

add_executable(tsubaki src/common/main.cpp)

target_link_libraries(tsubaki PRIVATE tsubaki_core)

if(WIN32 AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    # The entry point is wmain, so argv arrives as UTF-16; MinGW has to be told.
    target_link_options(tsubaki PRIVATE -municode)
endif()

# ---- tsubaki-tests ----------------------------------------------------------

# On by default through include(CTest); pass -DBUILD_TESTING=OFF to build the
# single release binary only.

include(CTest)

if(BUILD_TESTING)
    add_executable(tsubaki-tests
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
        tests/src/general/test_runner.cpp

        tests/src/abi/test_support.cpp
        tests/src/abi/test_loading.cpp
        tests/src/abi/test_arguments.cpp
        tests/src/abi/test_digests.cpp
        tests/src/abi/test_runner.cpp

        tests/src/test_differential.cpp)

    target_link_libraries(tsubaki-tests PRIVATE tsubaki_core)
    target_include_directories(tsubaki-tests PRIVATE ${CMAKE_SOURCE_DIR}/tests/include)

    # The ABI suite compiles fixture modules with this compiler at run time;
    # they are loaded into the test binary, so it has to be the same one.
    target_compile_definitions(tsubaki-tests PRIVATE
        TSUBAKI_TEST_CXX="${CMAKE_CXX_COMPILER}"
        TSUBAKI_INCLUDE_DIR="${CMAKE_SOURCE_DIR}/include")

    if(WIN32 AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_link_options(tsubaki-tests PRIVATE -municode)
    endif()

    add_test(NAME general COMMAND tsubaki-tests general)
    add_test(NAME abi COMMAND tsubaki-tests abi)
    add_test(NAME differential COMMAND tsubaki-tests differential)
    # 2 means nothing could be compared, not that a comparison failed.
    set_tests_properties(differential PROPERTIES SKIP_RETURN_CODE 2)
endif()

# ---- install ----------------------------------------------------------------

install(TARGETS tsubaki RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")

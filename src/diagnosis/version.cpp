// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "diagnoses.hpp"

#include <iostream>
#include <ostream>
#include <string>
#include <thread>

#if !defined(TSUBAKI_NOSSL)
#include <openssl/crypto.h>
#endif

namespace tsubaki
{
namespace
{
std::string compiler_prober()
{
#if defined(__clang__)
    return "Clang " + std::string(__clang_version__);
#elif defined(__GNUC__)
    return "GCC " + std::string(__VERSION__);
#elif defined(_MSC_VER)
    return "MSVC " + std::string(_MSC_VER);
#else
    return "Unknown";
#endif
}

std::string platform_prober()
{
    std::string result;
#if defined(__APPLE__)
    result = "macOS";
#elif defined(__linux__)
    result = "Linux";
#elif defined(__FreeBSD__)
    result = "FreeBSD";
#elif defined(__NetBSD__)
    result = "NetBSD";
#elif defined(__OpenBSD__)
    result = "OpenBSD";
#elif defined(__DragonFly__)
    result = "DragonFly";
#elif defined(__illumos__)
    result = "illumos";
#elif defined(__sun)
    result = "Solaris";
#elif defined(__CYGWIN__)
    result = "Cygwin";
#elif defined(_WIN32)
    result = "Windows";
#else
    result = "Unknown OS";
#endif
    result += " (";
#if defined(__x86_64__) || defined(_M_X64)
    result += "x86_64";
#elif defined(__aarch64__) || defined(_M_ARM64)
#if defined(__APPLE__) || defined(_WIN32)
    result += "arm64";
#else
    result += "aarch64";
#endif
#elif defined(__riscv) && defined(__riscv_xlen) && __riscv_xlen == 64
    result += "riscv64";
#elif defined(__loongarch64) ||                                                \
    (defined(__loongarch__) && defined(__loongarch_lp64))
    result += "loongarch64";
#elif defined(__powerpc64__) && defined(__BYTE_ORDER__) &&                     \
    __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    result += "ppc64le";
#elif defined(__powerpc64__) && defined(__BYTE_ORDER__) &&                     \
    __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    result += "ppc64";
#elif defined(__i386__) || defined(_M_IX86)
    result += "x86";
#elif defined(__arm__) || defined(_M_ARM)
#if (defined(__ARM_ARCH) && __ARM_ARCH >= 7) || defined(_M_ARM)
    result += "armv7l";
#else
    result += "arm";
#endif
#else
    result += "unknown arch";
#endif

#if defined(__GLIBC__)
    result += ", glibc " + std::to_string(__GLIBC__) + '.' +
              std::to_string(__GLIBC_MINOR__);
#elif defined(__ANDROID__)
    result += ", bionic";
#elif defined(__linux__) && !defined(__UCLIBC__)
    // musl defines no self-identifying macro; glibc-free Linux is musl here.
    result += ", musl";
#endif

#if defined(__MINGW32__)
    result += ", mingw";
#endif

#if defined(_LIBCPP_VERSION)
    result += ", libc++";
#elif defined(__GLIBCXX__)
    result += ", libstdc++";
#elif defined(_MSVC_STL_VERSION)
    result += ", MSVC STL";
#endif
    result += ')';

    return result;
}

std::string cpu_feature_prober()
{
    std::string result;
#if (defined(__x86_64__) || defined(__i386__)) &&                              \
    (defined(__GNUC__) || defined(__clang__))
    const auto concat = [&result](const char *name)
    {
        if (!result.empty())
            result += ' ';
        result += name;
    };
    // __builtin_cpu_supports() only accepts string literals.
    if (__builtin_cpu_supports("aes"))
        concat("aes");
    if (__builtin_cpu_supports("avx2"))
        concat("avx2");
    if (__builtin_cpu_supports("sha"))
        concat("sha");
    if (__builtin_cpu_supports("avx512f"))
        concat("avx512f");
#endif
    if (result.empty())
        result = "not reported";
    return result;
}

std::string cxxstd_prober()
{
#if __cplusplus >= 202603L
    return "C++26";
#elif __cplusplus >= 202302L
    return "C++23";
#elif __cplusplus >= 202002L
    return "C++20";
#elif __cplusplus >= 201703L
    return "C++17";
#else
    return "C++" + std::to_string(__cplusplus);
#endif
}

std::string build_config_prober()
{
    std::string result;
#if defined(NDEBUG)
    result = "release";
#else
    result = "debug";
#endif
#if defined(__OPTIMIZE__)
    result += ", optimized";
#else
    result += ", unoptimized";
#endif
    return result;
}

std::string openssl_ver_prober()
{
#if defined(OPENSSL_FULL_VERSION_STRING)
    return OpenSSL_version(OPENSSL_FULL_VERSION_STRING);
#elif defined(OPENSSL_VERSION_STRING)
    return OpenSSL_version(OPENSSL_VERSION_STRING);
#elif !defined(TSUBAKI_NOSSL)
    // 1.1.1 knows this argument as OPENSSL_VERSION, without the _STRING suffix.
    return OpenSSL_version(OPENSSL_VERSION);
#else
    return "(Built without OpenSSL)";
#endif
}

std::string builtin_mac_prober()
{
#if defined(TSUBAKI_NOMAC) || defined(TSUBAKI_NOSSL)
    return "no";
#else
    return "yes";
#endif
}

std::string commit_prober()
{
#if defined(TSUBAKI_GIT_COMMIT)
    return TSUBAKI_GIT_COMMIT;
#else
    return "unknown";
#endif
}

std::string branch_prober()
{
#if defined(TSUBAKI_GIT_BRANCH)
    return TSUBAKI_GIT_BRANCH;
#else
    return "unknown";
#endif
}
} // namespace

void show_version(std::ostream &os)
{
    // First line stays machine-parseable: "<name> <version>".
    os << "Tsubaki-Next " << version;
#if defined(TSUBAKI_BETA)
    os << "-beta\n";
#else
    os << "\n";
#endif
    os << "     Commit:         " << commit_prober() << '\n';
    os << "     Branch:         " << branch_prober() << '\n';
    os << "     C++ Standard:   " << cxxstd_prober() << '\n';
    os << "     Compiler:       " << compiler_prober() << '\n';
    os << "     Build config:   " << build_config_prober() << '\n';
    os << "     OpenSSL:        " << openssl_ver_prober() << '\n';
    os << "     Built-in MAC:   " << builtin_mac_prober() << '\n';
    os << "     Platform:       " << platform_prober() << '\n';
    os << "     CPU features:   " << cpu_feature_prober() << '\n';
    os << "     CPU threads:    "
       << std::to_string(std::thread::hardware_concurrency()) << '\n';
    os << "     License:        GPL-2.0-only" << '\n';
    os << "     Homepage:       "
          "https://github.com/Lawrence-Charland/Tsubaki-Next"
       << '\n';
}
} // namespace tsubaki

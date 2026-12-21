// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#ifndef LCPROJECTS_TSUBAKI_DIAGNOSES_HPP
#define LCPROJECTS_TSUBAKI_DIAGNOSES_HPP

#include <ostream>
#include <string>
#include <version>

// Injected by CMake through target_compile_definitions(). The fallback keeps
// IDE builds and single-file compiles working.
#ifndef TSUBAKI_VERSION
#define TSUBAKI_VERSION "unknown"
#endif

#if defined(__cpp_lib_syncbuf) && __cpp_lib_syncbuf >= 201803L
#define TSUBAKI_HAS_SYNCSTREAM 1
#else
#define TSUBAKI_HAS_SYNCSTREAM 0
#endif

namespace tsubaki
{
inline constexpr const char *version = TSUBAKI_VERSION;

void print_help(std::ostream &os, const std::string &program);

void list_algorithm(std::ostream &os);

void show_version(std::ostream &os);

void print_completion(std::ostream &os);
} // namespace tsubaki

#endif

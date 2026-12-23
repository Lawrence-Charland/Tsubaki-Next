// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland
// Assisted by DeepSeek.
//
// Suite-internal helpers and the case list of the general suite. Not installed
// and not part of the public surface: `harness.hpp` is.

#ifndef TSUBAKI_TESTS_SUPPORT_HPP
#define TSUBAKI_TESTS_SUPPORT_HPP

#include "test_harness.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

// Fixture at global scope so the suite name GoogleTest reports is
// `general_test`.
class general_test : public ::testing::Test
{
  protected:
    tsubakit::test_instance test;
};

namespace tsubakit::general
{
#if defined(_WIN32)
inline constexpr bool is_windows = true;
#else
inline constexpr bool is_windows = false;
#endif

inline const std::string sha256_header = "# Algorithm:         sha256\n";

// Why a case that needs a keyed algorithm is skipped: such a build has none.
inline const std::string no_mac_reason = "built without EVP_MAC";

std::string skip_reason(const std::string &needs);

// Writes text as bytes, with CRLF folded to LF the way Python's read_text does.
std::string read_text(const std::filesystem::path &path);

// The lines of a listing that are neither empty nor comments.
std::vector<std::string> body_lines(const std::string &text);

size_t count_of(const std::string &text, const std::string &needle);

// Python's line.split(None, 1): the first token, then the rest.
std::pair<std::string, std::string> head_tail(const std::string &line);

std::vector<std::string> lines_starting_with(const std::string &text,
                                             const std::string &prefix);

std::string random_bytes(size_t count);

std::string repeat(const std::string &text, size_t times);

std::vector<std::string> sorted(std::vector<std::string> items);

} // namespace tsubakit::general

#endif

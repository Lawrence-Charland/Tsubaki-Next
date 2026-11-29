// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland
//
// Suite-internal helpers and the case list of the general suite. Not installed
// and not part of the public surface: `harness.hpp` is.

#ifndef TSUBAKI_TESTS_SUPPORT_HPP
#define TSUBAKI_TESTS_SUPPORT_HPP

#include "harness.hpp"

#include <cstddef>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace tests::general
{
#if defined(_WIN32)
inline constexpr bool is_windows = true;
#else
inline constexpr bool is_windows = false;
#endif

inline const std::string sha256_header = "# Algorithm:         sha256\n";

std::string skip_reason(const std::string &needs);

// Writes text as bytes, with CRLF folded to LF the way Python's read_text does.
std::string read_text(const std::filesystem::path &path);

// The lines of a listing that are neither empty nor comments.
std::vector<std::string> body_lines(const std::string &text);

std::size_t count_of(const std::string &text, const std::string &needle);

// Python's line.split(None, 1): the first token, then the rest.
std::pair<std::string, std::string> head_tail(const std::string &line);

std::vector<std::string> lines_starting_with(const std::string &text,
                                             const std::string &prefix);

std::string random_bytes(std::size_t count);

std::string repeat(const std::string &text, std::size_t times);

std::vector<std::string> sorted(std::vector<std::string> items);


void test_basic(Harness &h, const std::filesystem::path &root);

void test_excludes(Harness &h, const std::filesystem::path &root);

void test_lists(Harness &h, const std::filesystem::path &root);

void test_error_paths(Harness &h, const std::filesystem::path &root);

void test_algorithms_and_streams(Harness &h,
                                 const std::filesystem::path &root);

void test_paths_and_report(Harness &h, const std::filesystem::path &root);

void test_subcommands_and_exit_codes(Harness &h,
                                     const std::filesystem::path &root);

void test_key_lengths(Harness &h, const std::filesystem::path &root);

void test_key_files(Harness &h, const std::filesystem::path &root);

void test_special_files(Harness &h, const std::filesystem::path &root);

void test_verify(Harness &h, const std::filesystem::path &root);

void test_cmp(Harness &h, const std::filesystem::path &root);

void test_manifest_lines(Harness &h, const std::filesystem::path &root);

void test_stdout_output(Harness &h, const std::filesystem::path &root);

void test_use_algo(Harness &h, const std::filesystem::path &root);

void test_verify_streams(Harness &h, const std::filesystem::path &root);

void test_text_key(Harness &h, const std::filesystem::path &root);

void test_completion(Harness &h, const std::filesystem::path &root);

void test_crlf(Harness &h, const std::filesystem::path &root);
} // namespace tests::general

int run_general(const char *argv0);

#endif

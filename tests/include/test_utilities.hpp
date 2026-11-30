// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland
//
// Text, file and digest helpers the suites use to judge what the program
// printed. Nothing here touches the process under test: harness.hpp does.

#ifndef TSUBAKI_TESTS_UTILITIES_HPP
#define TSUBAKI_TESTS_UTILITIES_HPP

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

namespace tsubakit
{
void section(const std::string &title);

// `# Name: value` from the report block, trimmed; empty when absent.
std::string field(const std::string &text, const std::string &name);

// Lines shaped like a result: hex of `width` digits, a space, then the path.
std::vector<std::string> result_lines(const std::string &text,
                                      std::size_t width = 64);

std::size_t count_results(const std::string &text, std::size_t width = 64);

// Hex digest of a file, independent of the program under test.
std::string digest(const std::filesystem::path &path,
                   const std::string &algo = "sha256");

// The same for bytes already in memory.
std::string digest_bytes(const std::string &bytes,
                         const std::string &algo = "sha256");

// The whole file, byte for byte.
std::string read_file(const std::filesystem::path &path);

// Writes bytes, creating parent directories; returns the path.
std::filesystem::path write(const std::filesystem::path &path,
                            const std::string &bytes);

// The path the way the program prints it: forward slashes everywhere.
std::string pstr(const std::filesystem::path &path);

std::vector<std::string> split_lines(const std::string &text);

std::vector<std::string> split_ws(const std::string &text);

std::vector<std::string> split(const std::string &text, char sep);

std::string join(const std::vector<std::string> &parts, const char *sep);

bool contains(const std::string &haystack, const std::string &needle);

bool starts_with(const std::string &text, const std::string &prefix);

bool ends_with(const std::string &text, const std::string &suffix);

std::string trimmed(const std::string &text);
} // namespace tsubakit

#endif

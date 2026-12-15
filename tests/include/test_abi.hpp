// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland
// Assisted by DeepSeek.
//
// Suite-internal helpers for the provider ABI cases: the prebuilt fixture
// modules and the small parsers for `-a` output.

#ifndef TSUBAKI_TESTS_ABI_HPP
#define TSUBAKI_TESTS_ABI_HPP

#include "dpheader.hpp"
#include "test_harness.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <optional>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

// Fixture at global scope so the suite name GoogleTest reports is `abi_test`.
class abi_test : public ::testing::Test
{
  protected:
    tsubakit::test_instance test;
};

namespace tsubakit::abi
{
#if defined(_WIN32)
inline constexpr const char *ext = ".dll";
inline constexpr char path_separator = ';';
inline constexpr bool windows = true;
#else
inline constexpr const char *ext = ".so";
inline constexpr char path_separator = ':';
inline constexpr bool windows = false;
#endif

// The prebuilt module for one fixture name; the file stem is the module name.
std::filesystem::path fixture(const std::string &name);

// The file name a fixture module has.
std::string module_file(const std::string &name);

// Whether stderr is the single `DPF Error:` line a module that got past its
// name symbol leaves on stderr. The path, code and reason are checked; the
// quote style and the exact wording around them are not contract.
bool dpf_error_matches(const std::string &err, std::errc code,
                       const std::filesystem::path &module,
                       const std::string &why);

// One directory holding the modules a case should see.
std::filesystem::path staging(const std::filesystem::path &root,
                              const std::string &label,
                              const std::vector<std::filesystem::path> &mods);
std::vector<std::pair<std::string, std::string>>
env_for(const std::vector<std::filesystem::path> &dirs);

// The `-a` row for one provider: [keyed, extra args, source].
std::optional<std::vector<std::string>> provider_row(const std::string &text,
                                                     const std::string &name);
// The "(N dynamic algorithms loaded)" count, when the run printed one.
std::optional<int> loaded_count(const std::string &text);

} // namespace tsubakit::abi

#endif

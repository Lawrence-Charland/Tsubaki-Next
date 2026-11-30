// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland
//
// Suite-internal helpers for the provider ABI cases: the module source blocks,
// the compiler wrapper and the small parsers for `-a` output.

#ifndef TSUBAKI_TESTS_ABI_HPP
#define TSUBAKI_TESTS_ABI_HPP

#include "test_harness.hpp"

#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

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

// The argument script the `args` modules declare.
inline constexpr const char *args_script =
    "{ entry_name = lev; entry_type = option; short_name = L; "
    "max_value_count = 1; min_value_count = 1; }";

std::string block_name(const std::string &name);
std::string block_is_keyed(bool value);
std::string block_check_key(int length);
std::string block_algo_info(const std::string &text);
std::string block_need_args(bool value);
std::string block_arg_def(const std::optional<std::string> &script);
std::string block_take_args(const std::string &message = {});
// A digest that only proves the file could be opened.
std::string block_digest(const std::string &digest);
// The digest carries the key length, so a byte string is visible.
std::string block_digest_key_length(const std::string &prefix);
std::string module(const std::string &name,
                   const std::vector<std::string> &blocks);

// The file name a module gets once built.
std::string module_file(const std::string &name);

// The `DPF Error:` line a module that got past its name symbol leaves on
// stderr; the loader prints it on every run without changing the exit status.
std::string dpf_error(std::errc code, const std::filesystem::path &module,
                      const std::string &why);

class build_error : public std::runtime_error
{
  public:
    explicit build_error(const std::string &what) : std::runtime_error(what) {}
};

class builder
{
  public:
    builder(std::string compiler, std::filesystem::path outdir,
            std::filesystem::path include);
    std::filesystem::path build(test_instance &test,
                                const std::string &filename,
                                const std::string &source);

  private:
    std::string compiler_;
    std::filesystem::path outdir_;
    std::filesystem::path include_;
};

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

void test_minimal_module(test_instance &test, const std::filesystem::path &root,
                         const std::filesystem::path &plain);
void test_key_switch(test_instance &test, const std::filesystem::path &root,
                     const std::filesystem::path &unkeyed_false,
                     const std::filesystem::path &laxness);
void test_keyed_module(test_instance &test, const std::filesystem::path &root,
                       const std::filesystem::path &keyed,
                       const std::filesystem::path &keyed_no_check);
void test_builtin_shadow(test_instance &test, const std::filesystem::path &root,
                         const std::filesystem::path &shadow);
void test_scan(test_instance &test, const std::filesystem::path &root,
               const std::filesystem::path &plain,
               const std::filesystem::path &dupe_a,
               const std::filesystem::path &dupe_b);
void test_argument_trio(test_instance &test, const std::filesystem::path &root,
                        const std::filesystem::path &args_false,
                        const std::filesystem::path &args_no_script,
                        const std::filesystem::path &args_no_take);
void test_algo_output(test_instance &test, const std::filesystem::path &root,
                      const std::filesystem::path &info,
                      const std::filesystem::path &args_bad,
                      const std::filesystem::path &args);
void test_argument_handling(test_instance &test,
                            const std::filesystem::path &root,
                            const std::filesystem::path &args,
                            const std::filesystem::path &args_reject,
                            const std::filesystem::path &args_bad,
                            const std::filesystem::path &args_null);
void test_digest_crossing(test_instance &test,
                          const std::filesystem::path &root,
                          const std::filesystem::path &fails,
                          const std::filesystem::path &keyed,
                          const std::filesystem::path &wide,
                          const std::filesystem::path &args);
void test_one_scan(test_instance &test, const std::filesystem::path &root,
                   const std::filesystem::path &shadow,
                   const std::filesystem::path &keyed_no_check);
} // namespace tsubakit::abi

int run_abi(const char *argv0, const std::string &compiler);

#endif

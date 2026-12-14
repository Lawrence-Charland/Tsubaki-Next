// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland
// Assisted by DeepSeek.
//
// Shared plumbing for the black-box suites. Every case runs the program in a
// fresh child process: `dpf_instance::ins()` scans the provider directories
// once per process, and a hung case has to be killable, so one process per
// case is a requirement, not a convenience.
//
// test_instance owns the scratch directory and spawns those children. The
// assertion and reporting layer is GoogleTest (test_main.cpp sets the program
// path before any fixture constructs a test_instance).

#ifndef TSUBAKI_TESTS_HARNESS_HPP
#define TSUBAKI_TESTS_HARNESS_HPP

#include <filesystem>
#include <iosfwd>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace tsubakit
{
// A suite that could not run at all: neither a pass nor a failure.
constexpr int incomplete = 2;
void mark_incomplete();
bool test_incomplete();

struct run_result
{
    int rc = 0;
    std::string out;
    std::string err;
};

// `rc=0 out=... err=...`, the empty streams left out.
std::ostream &operator<<(std::ostream &os, const run_result &result);

struct run_options
{
    // No value: stdin is /dev/null, so a case that waits for input cannot hang.
    std::optional<std::string> stdin_data;
    // Zero: wait forever. Otherwise the child is killed and rc becomes 124.
    int timeout_ms = 0;
    std::optional<std::filesystem::path> cwd;
    // Added to the inherited environment.
    std::vector<std::pair<std::string, std::string>> env;
};

// One token of a child command line. A path turns into the text the program
// prints for it, so a case passes paths and lets the type do the quoting.
struct arg
{
    std::string text;

    arg(const char *token) : text(token)
    {
    }
    arg(std::string token) : text(std::move(token))
    {
    }
    arg(const std::filesystem::path &path) : text(path.generic_string())
    {
    }
};

// This process's own command line as UTF-8, whatever main() was handed.
std::vector<std::string> command_line(int argc, char *argv[]);
#if defined(_WIN32)
std::vector<std::string> command_line(int argc, wchar_t *argv[]);
#endif

// The executable this process is; set once in main() and read by every
// test_instance constructed afterwards.
void set_program(const char *argv0);

// One suite run: where the binary sits and the scratch directory (removed by
// the destructor).
class test_instance
{
  private:
    // The binary this process is, and the scratch directory under the system
    // one: both belong to the instance, not to any single case.
    static std::filesystem::path self_path(const char *argv0);
    static std::filesystem::path make_root();

    std::filesystem::path self_;
    std::filesystem::path root_;
    int runs_ = 0;

  public:
    test_instance();
    ~test_instance();
    test_instance(const test_instance &) = delete;
    test_instance &operator=(const test_instance &) = delete;

    const std::filesystem::path &root() const;

    run_result run(const std::vector<arg> &args, const run_options &opts = {});
    // Runs an arbitrary program, for the reference tools of the differential
    // suite. argv[0] is the program itself.
    run_result process(const std::vector<arg> &argv,
                       const run_options &opts = {});
    run_result sum(const std::vector<arg> &args, const run_options &opts = {});
    run_result verify(const std::vector<arg> &args,
                      const run_options &opts = {});
    run_result cmp(const std::vector<arg> &args, const run_options &opts = {});
};

} // namespace tsubakit

#endif

// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland
//
// Shared plumbing for the black-box suites. Every case runs the program in a
// fresh child process: `dpf_instance::ins()` scans the provider directories
// once per process, and a hung case has to be killable, so one process per
// case is a requirement, not a convenience.

#ifndef TSUBAKI_TESTS_HARNESS_HPP
#define TSUBAKI_TESTS_HARNESS_HPP

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace tests
{
struct Run
{
    int rc = 0;
    std::string out;
    std::string err;
};

struct Options
{
    // No value: stdin is /dev/null, so a case that waits for input cannot hang.
    std::optional<std::string> stdin_data;
    // Zero: wait forever. Otherwise the child is killed and rc becomes 124.
    int timeout_ms = 0;
    std::optional<std::filesystem::path> cwd;
    // Added to the inherited environment.
    std::vector<std::pair<std::string, std::string>> env;
};

class Harness
{
  public:
    explicit Harness(const char *argv0);
    ~Harness();
    Harness(const Harness &) = delete;
    Harness &operator=(const Harness &) = delete;

    const std::filesystem::path &root() const
    {
        return root_;
    }

    Run run(const std::vector<std::string> &args, const Options &opts = {});
    // Runs an arbitrary program, for the reference tools of the differential
    // suite. argv[0] is the program itself.
    Run process(const std::vector<std::string> &argv, const Options &opts = {});
    Run sum(const std::vector<std::string> &args, const Options &opts = {});
    Run verify(const std::vector<std::string> &args, const Options &opts = {});
    Run cmp(const std::vector<std::string> &args, const Options &opts = {});

    void ok(const std::string &id, const std::string &name);
    void bad(const std::string &id, const std::string &name,
             const std::string &detail = {});
    void check(const std::string &id, const std::string &name, bool passed,
               const std::string &detail = {});
    void skip(const std::string &id, const std::string &name,
              const std::string &reason);
    void xpass(const std::string &id, const std::string &name);
    void xfail(const std::string &id, const std::string &name,
               const std::string &detail = {});
    void regression(const std::string &id, const std::string &name, int broken,
                    const std::string &detail);

    // Closing count, then the three lists; returns 1 if anything failed.
    int report() const;

  private:
    std::filesystem::path self_;
    std::filesystem::path root_;
    int runs_ = 0;
    int passed_ = 0;
    int failed_ = 0;
    int known_ = 0;
    int skipped_ = 0;
    std::vector<std::string> failed_names_;
    std::vector<std::string> known_names_;
    std::vector<std::string> skipped_names_;
};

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

// Writes bytes, creating parent directories;
//  returns the path.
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
} // namespace tests

#endif

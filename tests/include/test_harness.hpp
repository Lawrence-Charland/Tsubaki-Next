// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland
//
// Shared plumbing for the black-box suites. Every case runs the program in a
// fresh child process: `dpf_instance::ins()` scans the provider directories
// once per process, and a hung case has to be killable, so one process per
// case is a requirement, not a convenience.
//
// test_instance owns the scratch directory and spawns those children. The
// verdicts are recorded by the free functions at the bottom, which only touch
// the tally the instance carries.

#ifndef TSUBAKI_TESTS_HARNESS_HPP
#define TSUBAKI_TESTS_HARNESS_HPP

#include <filesystem>
#include <iomanip>
#include <iosfwd>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace tsubakit
{
// A suite that could not run at all: neither a pass nor a failure.
constexpr int incomplete = 2;

struct run_result
{
    int rc = 0;
    std::string out;
    std::string err;
};

// `rc=0 out=... err=...`, the empty streams left out; the detail of check().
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

// One suite run: where the binary sits, the scratch directory (removed by the
// destructor), the arguments every case spawns, and the tally report() prints.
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
    explicit test_instance(const char *argv0);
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

    int passed = 0;
    int failed = 0;
    int skipped = 0;
    std::vector<std::string> failed_names;
    std::vector<std::string> skipped_names;
};

struct test_label
{
    std::string head;
    std::string connect = "-";
    unsigned counter = 0;
    unsigned counter_width = 2;
    test_label(const std::string &head_) : head(head_)
    {
    }

    std::string string() const
    {
        std::ostringstream ss;
        ss << head << connect << std::setfill('0') << std::setw(counter_width)
           << std::to_string(counter);
        return ss.str();
    }
};

inline std::ostream &operator<<(std::ostream &os, const test_label &tl)
{
    os << tl.string();
    return os;
}

inline test_label &operator++(test_label &tl)
{
    tl.counter++;
    return tl;
}

inline test_label operator++(test_label &tl, int)
{
    test_label result(tl);
    tl.counter++;
    return result;
}

// `id` is a reserved slot: an empty one prints nothing, so a case needs no
// number, but a label can be supplied later without changing the call shape.
void check(test_instance &test, const std::string &id, const std::string &name,
           bool ok, const std::string &detail = {});
// The same, with the run itself as the detail: `rc=1 out=... err=...`, then
// whatever the case wants to add.
void check(test_instance &test, const std::string &id, const std::string &name,
           bool assertion, const run_result &seen,
           const std::string &extra = {});
void skip(test_instance &test, const std::string &id, const std::string &name,
          const std::string &reason);

// A label stands in for the id. The call site advances it with ++, so the
// number is visible where the case is written.
void check(test_instance &test, const test_label &label,
           const std::string &name, bool assertion, const std::string &detail = {});
void check(test_instance &test, const test_label &label,
           const std::string &name, bool assertion, const run_result &seen,
           const std::string &extra = {});
void skip(test_instance &test, const test_label &label,
          const std::string &name, const std::string &reason);
// Closing count, then the two lists; returns 1 if anything failed.
int report(const test_instance &test);
} // namespace tsubakit

#endif

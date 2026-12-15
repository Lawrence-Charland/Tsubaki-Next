// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland
// Assisted by DeepSeek.

#include "test_harness.hpp"
#include "test_utilities.hpp"

#include <reproc++/reproc.hpp>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <cwchar>
#include <windows.h>
#else
#include <unistd.h>
extern char **environ;
#endif

#if !defined(TSUBAKI_BIN)
#error "TSUBAKI_BIN must name the built tsubaki executable"
#endif

namespace tsubakit
{
namespace
{
bool &incomplete_flag()
{
    static bool value = false;
    return value;
}

bool report_fields_match(
    const std::string &report,
    std::initializer_list<std::pair<const char *, const char *>> fields)
{
    for (const auto &[name, want] : fields)
        if (field(report, name) != want)
            return false;
    return true;
}

#if defined(_WIN32)
std::string utf8_from_wide(const wchar_t *text)
{
    const int size = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0,
                                         nullptr, nullptr);
    if (size <= 0)
        return {};
    std::string out(static_cast<size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text, -1, out.data(), size, nullptr,
                        nullptr);
    out.pop_back();
    return out;
}
#endif

// reproc only appends variables, so an override loses to a variable already in
// the parent environment. Build the whole block with the overrides applied.
std::vector<std::pair<std::string, std::string>> child_environment(
    const std::vector<std::pair<std::string, std::string>> &overrides)
{
    std::vector<std::pair<std::string, std::string>> entries;
#if defined(_WIN32)
    if (wchar_t *block = GetEnvironmentStringsW())
    {
        for (const wchar_t *p = block; *p; p += std::wcslen(p) + 1)
        {
            const std::string entry = utf8_from_wide(p);
            const auto eq = entry.find('=');
            if (eq != std::string::npos)
                entries.emplace_back(entry.substr(0, eq),
                                     entry.substr(eq + 1));
        }
        FreeEnvironmentStringsW(block);
    }
#else
    for (char **entry = ::environ; entry && *entry; ++entry)
    {
        const std::string text(*entry);
        const auto eq = text.find('=');
        if (eq != std::string::npos)
            entries.emplace_back(text.substr(0, eq), text.substr(eq + 1));
    }
#endif
    for (const auto &[name, value] : overrides)
    {
        entries.erase(
            std::remove_if(entries.begin(), entries.end(),
                           [&](const auto &item) { return item.first == name; }),
            entries.end());
        entries.emplace_back(name, value);
    }
    return entries;
}
} // namespace

void mark_incomplete()
{
    incomplete_flag() = true;
}

bool test_incomplete()
{
    return incomplete_flag();
}

std::filesystem::path test_instance::make_root()
{
#if defined(_WIN32)
    const unsigned long pid = GetCurrentProcessId();
#else
    const unsigned long pid = static_cast<unsigned long>(::getpid());
#endif
    char suffix[64]{};
    std::snprintf(
        suffix, sizeof suffix, "tsubaki-tests-%lu-%u", pid,
        static_cast<unsigned>(
            std::chrono::steady_clock::now().time_since_epoch().count() %
            100000u));
    const auto root = std::filesystem::temp_directory_path() / suffix;
    std::filesystem::create_directories(root);
    return root;
}

std::vector<std::string> command_line(int argc, char **argv)
{
    return std::vector<std::string>(argv, argv + argc);
}

test_instance::test_instance() : root_(make_root())
{
}

test_instance::~test_instance()
{
    std::error_code ignored;
    std::filesystem::remove_all(root_, ignored);
}

const std::filesystem::path &test_instance::root() const
{
    return root_;
}

run_result test_instance::run(const std::vector<arg> &args,
                              const run_options &opts)
{
    std::vector<arg> argv{arg(TSUBAKI_BIN)};
    argv.insert(argv.end(), args.begin(), args.end());
    return process(argv, opts);
}

run_result test_instance::process(const std::vector<arg> &argv,
                                  const run_options &opts)
{
    run_result result;
    const auto dir = root_ / ("run-" + std::to_string(++runs_));
    std::filesystem::create_directories(dir);
    const auto in_path = dir / "stdin";
    const auto out_path = dir / "stdout";
    const auto err_path = dir / "stderr";
    if (opts.stdin_data)
        write(in_path, *opts.stdin_data);

    std::vector<std::string> argv_text;
    argv_text.reserve(argv.size());
    for (const auto &token : argv)
        argv_text.push_back(token.text);

    const std::string in_text = in_path.string();
    const std::string out_text = out_path.string();
    const std::string err_text = err_path.string();
    const std::string cwd_text =
        opts.cwd ? opts.cwd->string() : std::string{};

    reproc::options options;
    options.env.behavior = reproc::env::empty;
    options.env.extra = child_environment(opts.env);
    if (!cwd_text.empty())
        options.working_directory = cwd_text.c_str();
    if (opts.stdin_data)
        options.redirect.in.path = in_text.c_str();
    else
        options.redirect.in.type = reproc::redirect::discard;
    options.redirect.out.path = out_text.c_str();
    options.redirect.err.path = err_text.c_str();

    reproc::process child;
    const std::error_code start_error = child.start(argv_text, options);
    if (start_error)
    {
        result.rc = 127;
        result.err = "could not start the child process: " +
                     start_error.message();
        return result;
    }

    const reproc::milliseconds wait_for =
        opts.timeout_ms > 0 ? reproc::milliseconds(opts.timeout_ms)
                            : reproc::infinite;
    auto [status, wait_error] = child.wait(wait_for);
    if (wait_error == std::errc::timed_out)
    {
        child.kill();
        child.wait(reproc::infinite);
        result.rc = 124;
    }
    else if (wait_error)
    {
        result.rc = 127;
        result.err = "could not wait for the child process: " +
                     wait_error.message();
        return result;
    }
    else
    {
        result.rc = status;
    }

    result.out = read_file(out_path);
    result.err = read_file(err_path);
    return result;
}

run_result test_instance::sum(const std::vector<arg> &args,
                              const run_options &opts)
{
    std::vector<arg> with_command{"sum"};
    with_command.insert(with_command.end(), args.begin(), args.end());
    return run(with_command, opts);
}

run_result test_instance::verify(const std::vector<arg> &args,
                                 const run_options &opts)
{
    std::vector<arg> with_command{"verify"};
    with_command.insert(with_command.end(), args.begin(), args.end());
    return run(with_command, opts);
}

run_result test_instance::cmp(const std::vector<arg> &args,
                              const run_options &opts)
{
    std::vector<arg> with_command{"cmp"};
    with_command.insert(with_command.end(), args.begin(), args.end());
    return run(with_command, opts);
}

std::ostream &operator<<(std::ostream &os, const run_result &result)
{
    os << "rc=" << result.rc;
    if (!result.out.empty())
        os << " out=" << result.out;
    if (!result.err.empty())
        os << " err=" << result.err;
    return os;
}

bool report_matches(
    const run_result &result, int rc,
    std::initializer_list<std::pair<const char *, const char *>> fields)
{
    return result.rc == rc && report_fields_match(result.out, fields);
}

bool report_matches(
    const std::string &report,
    std::initializer_list<std::pair<const char *, const char *>> fields)
{
    return report_fields_match(report, fields);
}

} // namespace tsubakit

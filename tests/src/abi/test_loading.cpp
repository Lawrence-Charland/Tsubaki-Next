// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland
//
// Which files become providers, and what a module has to export to stay one.

#include "test_abi.hpp"
#include "test_harness.hpp"
#include "test_utilities.hpp"

#include <cctype>
#include <filesystem>
#include <string>
#include <vector>

namespace tsubakit::abi
{
namespace
{
std::string upper(const std::string &text)
{
    std::string out = text;
    for (auto &character : out)
        character = static_cast<char>(
            std::toupper(static_cast<unsigned char>(character)));
    return out;
}

std::vector<std::pair<std::string, std::string>>
env_of(const std::filesystem::path &dir)
{
    return env_for({dir});
}
} // namespace

void test_minimal_module(test_instance &test, const std::filesystem::path &root,
                         const std::filesystem::path &plain)
{
    tsubakit::section("A01-A03 The smallest module that works");
    const auto staged = staging(root, "minimal", {plain});
    run_options with_env;
    with_env.env = env_of(staged);

    auto result = test.run({"-a"}, with_env);
    const auto row = provider_row(result.out, "plain");
    check(
        test, "A01", "only a name and a checksum function are required to load",
        result.rc == 0 && row &&
            *row ==
                std::vector<std::string>{
                    "NO", "NO", tsubakit::pstr(staged / module_file("plain"))},
        result);

    result = test.run({"algo", "plain"}, with_env);
    const std::string want =
        "Source:     " + tsubakit::pstr(staged / module_file("plain")) +
        "\nNo information provided.\n";
    check(test, "A01b", "a module without algo info still answers `algo`",
          result.rc == 0 && result.out == want, result);

    const auto file = tsubakit::write(root / "a01.txt", "hello\n");
    result = test.sum({"plain", file}, with_env);
    check(test, "A01c", "the module's digest reaches the report",
          result.rc == 0 && tsubakit::contains(result.out, "0000abc1"), result);
}

void test_key_switch(test_instance &test, const std::filesystem::path &root,
                     const std::filesystem::path &unkeyed_false,
                     const std::filesystem::path &laxness)
{
    tsubakit::section("A02-A03 A missing key switch means unkeyed");
    auto staged = staging(root, "unkeyed_false", {unkeyed_false});
    run_options with_env;
    with_env.env = env_of(staged);
    auto result = test.run({"-a"}, with_env);
    const auto row = provider_row(result.out, "unkeyed_false");
    check(test, "A02", "is_keyed() returning false needs no checker to load",
          result.rc == 0 && row && row->front() == "NO", result);

    const auto file = tsubakit::write(root / "a03.txt", "hello\n");
    staged = staging(root, "laxness", {laxness});
    with_env.env = env_of(staged);
    result = test.sum({"laxness", file, "-k", "abcd"}, with_env);
    // The checker would reject every key; acceptance proves it was not called,
    // and the 00 shows the key was not handed over either.
    check(test, "A03", "an unkeyed module's checker is never consulted",
          result.rc == 0 && tsubakit::contains(result.out, "0000abc200") &&
              tsubakit::contains(result.err, "doesn't need key"),
          result);
}

void test_keyed_module(test_instance &test, const std::filesystem::path &root,
                       const std::filesystem::path &keyed,
                       const std::filesystem::path &keyed_no_check)
{
    tsubakit::section("A04-A05 A keyed module and its checker");
    auto staged = staging(root, "keyed_no_check", {keyed_no_check});
    run_options with_env;
    with_env.env = env_of(staged);
    auto result = test.run({"-a"}, with_env);
    const std::string want = dpf_error(std::errc::executable_format_error,
                                       staged / module_file("keyed_no_check"),
                                       "does not export every required symbol");
    check(test, "A04",
          "is_keyed() true without a checker fails the load loudly",
          result.rc == 0 && result.err == want &&
              !tsubakit::contains(result.out, "Dynamic providers"),
          result);

    result = test.sum({"keyed_no_check", root / "a04.txt"}, with_env);
    check(test, "A04b", "the refused module is not reachable by name",
          result.rc == 64 &&
              tsubakit::contains(result.err,
                                 "unknown algorithm: \"keyed_no_check\""),
          result);

    const auto file = tsubakit::write(root / "a05.txt", "hello\n");
    staged = staging(root, "keyed", {keyed});
    with_env.env = env_of(staged);
    result = test.run({"-a"}, with_env);
    const auto row = provider_row(result.out, "keyed");
    check(test, "A05", "a keyed module is listed as KEYED YES",
          row && row->front() == "YES",
          "row=" + (row ? tsubakit::join(*row, " ") : "missing"));

    result = test.sum({"keyed", file}, with_env);
    check(test, "A05b", "a keyed module asks for a key like a built-in one",
          result.rc == 64 &&
              tsubakit::contains(result.err, "\"keyed\" needs a key."),
          result);

    result = test.sum({"keyed", file, "-k", "abcde"}, with_env);
    check(test, "A05c",
          "the module's checker decides whether a key is acceptable",
          result.rc == 64 &&
              tsubakit::contains(result.err, "not valid for algorithm"),
          result);

    result = test.sum({"keyed", file, "-k", "abcd"}, with_env);
    check(test, "A05d", "an accepted key reaches the checksum function",
          result.rc == 0 && tsubakit::contains(result.out, "0000abc304"),
          result);
}

void test_builtin_shadow(test_instance &test, const std::filesystem::path &root,
                         const std::filesystem::path &shadow)
{
    tsubakit::section("A06 A module cannot shadow a built-in name");
    const auto staged = staging(root, "shadow", {shadow});
    run_options with_env;
    with_env.env = env_of(staged);
    auto result = test.run({"-a"}, with_env);
    const std::string want =
        dpf_error(std::errc::file_exists, staged / module_file("shadow"),
                  "claims the built-in name \"sha256\"");
    check(test, "A06", "a module claiming sha256 is refused at load",
          result.rc == 0 && result.err == want &&
              !tsubakit::contains(result.out, "Dynamic providers"),
          result);

    result = test.run({"algo", "sha256"}, with_env);
    check(test, "A06b", "sha256 still resolves to the built-in algorithm",
          result.rc == 0 &&
              tsubakit::starts_with(result.out, "Source:     built-in\n"),
          result, "out=" + result.out.substr(0, 40));
}

void test_scan(test_instance &test, const std::filesystem::path &root,
               const std::filesystem::path &plain,
               const std::filesystem::path &dupe_a,
               const std::filesystem::path &dupe_b)
{
    tsubakit::section("A07-A10 How the scan walks directories");
    const auto file = tsubakit::write(root / "a07.txt", "hello\n");
    const auto first = staging(root, "dupe_first", {dupe_a});
    const auto second = staging(root, "dupe_second", {dupe_b});

    run_options with_env;
    with_env.env = env_for({first, second});
    auto result = test.sum({"dupe", file}, with_env);
    check(test, "A07", "the first directory in the variable wins a duplicate",
          result.rc == 0 && tsubakit::contains(result.out, "0000d00a"), result);

    with_env.env = env_for({second, first});
    result = test.sum({"dupe", file}, with_env);
    check(test, "A07b", "reversing the order reverses the winner",
          result.rc == 0 && tsubakit::contains(result.out, "0000d00b"), result);

    const auto staged = root / "load" / "extensions";
    std::filesystem::create_directories(staged);
    const auto keep = std::filesystem::copy_options::overwrite_existing;
    std::filesystem::copy_file(plain, staged / module_file("plain"), keep);
    std::filesystem::copy_file(
        plain, staged / ("libx" + std::string(ext) + ".1"), keep);
    std::filesystem::copy_file(plain, staged / ("x" + upper(ext)), keep);
    with_env.env = env_of(staged);
    result = test.run({"-a"}, with_env);
    const int want_count = windows ? 2 : 1;
    const bool upper_seen = tsubakit::contains(result.out, "x" + upper(ext));
    const auto count = loaded_count(result.out);
    check(test, "A08",
          windows ? "a .dll extension matches in any case on Windows"
                  : "only an extension of exactly .so is loaded",
          result.rc == 0 && count && *count == want_count &&
              upper_seen == windows,
          result, " count=" + std::to_string(count.value_or(-1)));

    const auto garbage = root / "load" / "garbage";
    std::filesystem::create_directories(garbage);
    tsubakit::write(garbage / module_file("garbage"), "not an object file\n");
    std::filesystem::copy_file(plain, garbage / module_file("plain"), keep);
    with_env.env = env_of(garbage);
    result = test.run({"-a"}, with_env);
    const auto garbage_count = loaded_count(result.out);
    check(test, "A09",
          std::string("a ") + ext +
              " that is not loadable is skipped "
              "silently",
          result.rc == 0 && result.err.empty() && garbage_count &&
              *garbage_count == 1,
          result);

    with_env.env = env_for({root / "no-such-dir", root / "load" / "minimal"});
    result = test.run({"-a"}, with_env);
    const auto minimal_count = loaded_count(result.out);
    check(test, "A10", "a path that is not a directory is reported, not fatal",
          result.rc == 0 &&
              tsubakit::contains(result.err, "cannot access directory") &&
              minimal_count && *minimal_count == 1,
          result);
}
} // namespace tsubakit::abi

// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland
// Assisted by DeepSeek.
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

TEST_F(abi_test, minimal_module)
{
    const auto staged = staging(test.root(), "minimal", {fixture("plain")});
    run_options with_env;
    with_env.env = env_of(staged);

    auto result = test.run({"-a"}, with_env);
    const auto row = provider_row(result.out, "plain");
    const std::vector<std::string> want_row{
        "NO", "NO", tsubakit::pstr(staged / module_file("plain"))};
    EXPECT_TRUE(result.rc == 0 && row && *row == want_row)
        << "only a name and a checksum function are required to load | "
        << result;

    result = test.run({"algo", "plain"}, with_env);
    const std::string want =
        "Source:     " + tsubakit::pstr(staged / module_file("plain")) +
        "\nNo information provided.\n";
    EXPECT_TRUE(result.rc == 0 && result.out == want)
        << "a module without algo info still answers `algo` | " << result;

    const auto file = tsubakit::write(test.root() / "minimal.txt", "hello\n");
    result = test.sum({"plain", file}, with_env);
    EXPECT_TRUE(result.rc == 0 && tsubakit::contains(result.out, "0000abc1"))
        << "the module's digest reaches the report | " << result;
}

TEST_F(abi_test, key_switch)
{
    const auto &root = test.root();
    auto staged = staging(root, "unkeyed_false", {fixture("unkeyed_false")});
    run_options with_env;
    with_env.env = env_of(staged);
    auto result = test.run({"-a"}, with_env);
    const auto row = provider_row(result.out, "unkeyed_false");
    EXPECT_TRUE(result.rc == 0 && row && row->front() == "NO")
        << "is_keyed() returning false needs no checker to load | " << result;

    const auto file = tsubakit::write(root / "unkeyed.txt", "hello\n");
    staged = staging(root, "laxness", {fixture("laxness")});
    with_env.env = env_of(staged);
    result = test.sum({"laxness", file, "-k", "abcd"}, with_env);
    // The checker would reject every key; acceptance proves it was not called,
    // and the 00 shows the key was not handed over either.
    EXPECT_TRUE(result.rc == 0 && tsubakit::contains(result.out, "0000abc200"))
        << "an unkeyed module's checker is never consulted | " << result;
}

TEST_F(abi_test, keyed_module)
{
    const auto &root = test.root();
    auto staged = staging(root, "keyed_no_check", {fixture("keyed_no_check")});
    run_options with_env;
    with_env.env = env_of(staged);
    auto result = test.run({"-a"}, with_env);
    EXPECT_TRUE(result.rc == 0 &&
                dpf_error_matches(result.err,
                                  std::errc::executable_format_error,
                                  staged / module_file("keyed_no_check"),
                                  "does not export every required symbol") &&
                !provider_row(result.out, "keyed_no_check"))
        << "is_keyed() true without a checker fails the load loudly | "
        << result;

    result = test.sum({"keyed_no_check", root / "refused.txt"}, with_env);
    EXPECT_TRUE(result.rc == 64)
        << "the refused module is not reachable by name | " << result;

    const auto file = tsubakit::write(root / "keyed.txt", "hello\n");
    staged = staging(root, "keyed", {fixture("keyed")});
    with_env.env = env_of(staged);
    result = test.run({"-a"}, with_env);
    const auto row = provider_row(result.out, "keyed");
    EXPECT_TRUE(row && row->front() == "YES")
        << "a keyed module is listed as KEYED YES | "
        << "row=" << (row ? tsubakit::join(*row, " ") : "missing");

    result = test.sum({"keyed", file}, with_env);
    EXPECT_TRUE(result.rc == 64)
        << "a keyed module asks for a key like a built-in one | " << result;

    result = test.sum({"keyed", file, "-k", "abcde"}, with_env);
    EXPECT_TRUE(result.rc == 64)
        << "the module's checker decides whether a key is acceptable | "
        << result;

    result = test.sum({"keyed", file, "-k", "abcd"}, with_env);
    EXPECT_TRUE(result.rc == 0 && tsubakit::contains(result.out, "0000abc304"))
        << "an accepted key reaches the checksum function | " << result;
}

TEST_F(abi_test, abi_version)
{
    const auto staged = staging(test.root(), "old_abi", {fixture("old_abi")});
    run_options with_env;
    with_env.env = env_of(staged);
    const auto result = test.run({"-a"}, with_env);
    EXPECT_TRUE(result.rc == 0 &&
                dpf_error_matches(result.err,
                                  std::errc::executable_format_error,
                                  staged / module_file("old_abi"),
                                  "speaks ABI version 2, not " +
                                      std::to_string(TSUBAKI_ABI_VERSION)) &&
                !provider_row(result.out, "old_abi"))
        << "a module built for another major version does not load | "
        << result;
}

TEST_F(abi_test, builtin_shadow)
{
    const auto &root = test.root();
    const auto staged = staging(root, "shadow", {fixture("shadow")});
    run_options with_env;
    with_env.env = env_of(staged);
    auto result = test.run({"-a"}, with_env);
    EXPECT_TRUE(result.rc == 0 &&
                dpf_error_matches(result.err, std::errc::file_exists,
                                  staged / module_file("shadow"),
                                  "claims the built-in name") &&
                tsubakit::contains(result.err, "sha256") &&
                !provider_row(result.out, "shadow"))
        << "a module claiming sha256 is refused at load | " << result;

    result = test.run({"algo", "sha256"}, with_env);
    EXPECT_TRUE(result.rc == 0 &&
                tsubakit::starts_with(result.out, "Source:     built-in\n"))
        << "sha256 still resolves to the built-in algorithm | " << result;
}

TEST_F(abi_test, explicit_provider_overrides)
{
    const auto &root = test.root();
    const auto file = tsubakit::write(root / "override.txt", "hello\n");
    const auto scanned = staging(root, "override_scan", {fixture("dupe_a")});
    const auto manual = staging(root, "override_manual", {fixture("dupe_b")});
    run_options with_env;
    with_env.env = env_of(scanned);
    const auto result = test.sum(
        {"dupe", file, "--provider", manual / module_file("dupe_b")}, with_env);
    EXPECT_TRUE(result.rc == 0 && tsubakit::contains(result.out, "0000d00b"))
        << "--provider overrides a same-name provider from the scan | "
        << result;
}

TEST_F(abi_test, scan)
{
    if (windows)
        GTEST_SKIP() << "loading an invalid image blocks on a loader dialog";
    const auto &root = test.root();
    const auto file = tsubakit::write(root / "dupe.txt", "hello\n");
    const auto first = staging(root, "dupe_first", {fixture("dupe_a")});
    const auto second = staging(root, "dupe_second", {fixture("dupe_b")});

    run_options with_env;
    with_env.env = env_for({first, second});
    auto result = test.sum({"dupe", file}, with_env);
    EXPECT_TRUE(result.rc == 0 && tsubakit::contains(result.out, "0000d00a"))
        << "the first directory in the variable wins a duplicate | " << result;

    with_env.env = env_for({second, first});
    result = test.sum({"dupe", file}, with_env);
    EXPECT_TRUE(result.rc == 0 && tsubakit::contains(result.out, "0000d00b"))
        << "reversing the order reverses the winner | " << result;

    const auto staged = root / "load" / "extensions";
    std::filesystem::create_directories(staged);
    const auto keep = std::filesystem::copy_options::overwrite_existing;
    std::filesystem::copy_file(fixture("plain"), staged / module_file("plain"),
                               keep);
    // The listing is keyed by provider name, so the uppercase copy has to be a
    // module with a name of its own to stay visible.
    std::filesystem::copy_file(fixture("alt"), staged / ("x" + upper(ext)),
                               keep);
    with_env.env = env_of(staged);
    result = test.run({"-a"}, with_env);
    const int want_count = windows ? 2 : 1;
    const bool upper_seen = tsubakit::contains(result.out, "x" + upper(ext));
    const auto count = loaded_count(result.out);
    EXPECT_TRUE(result.rc == 0 && count && *count == want_count &&
                upper_seen == windows)
        << (windows ? "a .dll extension matches in any case on Windows"
                    : "only an extension of exactly .so is loaded")
        << " | " << result;

    const auto dotted = root / "load" / "dotted";
    std::filesystem::create_directories(dotted);
    std::filesystem::copy_file(
        fixture("plain"), dotted / ("libx" + std::string(ext) + ".1"), keep);
    with_env.env = env_of(dotted);
    result = test.run({"-a"}, with_env);
    const auto dotted_count = loaded_count(result.out);
    EXPECT_TRUE(result.rc == 0 && dotted_count && *dotted_count == 0)
        << "a " << ext << " that is not the last component is not a "
        << "provider | " << result;

    const auto garbage = root / "load" / "garbage";
    std::filesystem::create_directories(garbage);
    tsubakit::write(garbage / module_file("garbage"), "not an object file\n");
    std::filesystem::copy_file(fixture("plain"), garbage / module_file("plain"),
                               keep);
    with_env.env = env_of(garbage);
    result = test.run({"-a"}, with_env);
    const auto garbage_count = loaded_count(result.out);
    EXPECT_TRUE(result.rc == 0 && garbage_count && *garbage_count == 1)
        << "a " << ext << " that is not loadable is skipped | " << result;

    const auto minimal = staging(root, "minimal", {fixture("plain")});
    with_env.env = env_for({root / "no-such-dir", minimal});
    result = test.run({"-a"}, with_env);
    const auto minimal_count = loaded_count(result.out);
    EXPECT_TRUE(result.rc == 0 && minimal_count && *minimal_count == 1)
        << "a path that is not a directory is reported, not fatal | " << result;
}
} // namespace tsubakit::abi

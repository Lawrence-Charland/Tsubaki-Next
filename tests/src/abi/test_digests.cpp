// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland
// Assisted by DeepSeek.
//
// What crosses the boundary: the digest buffer, the key bytes, and the fact
// that one scan serves the whole process.

#include "test_abi.hpp"
#include "test_harness.hpp"
#include "test_utilities.hpp"

#include <filesystem>
#include <string>

namespace tsubakit::abi
{
TEST_F(abi_test, digest_crossing)
{
    const auto &root = test.root();
    const auto good = tsubakit::write(root / "good.txt", "hello\n");
    const auto bad = tsubakit::write(root / "bad.txt", "hello\n");
    auto staged = staging(root, "fails", {mods.at("fails")});
    run_options with_env;
    with_env.env = env_for({staged});
    auto result = test.sum({"fails", good, bad}, with_env);
    EXPECT_TRUE(
        result.rc == 1 &&
        tsubakit::contains(result.out, "<NONE>  " + tsubakit::pstr(bad)) &&
        tsubakit::field(result.out, "Failed") == "1" &&
        tsubakit::field(result.out, "Hashed") == "1" &&
        tsubakit::contains(result.out, "Permission denied"))
        << "a non-zero errcode fails that file and only that file | " << result;

    const auto file = tsubakit::write(root / "nul.txt", "hello\n");
    const auto key = tsubakit::write(root / "nul.key", std::string("a\0bc", 4));
    staged = staging(root, "keyed", {mods.at("keyed")});
    with_env.env = env_for({staged});
    result = test.sum({"keyed", file, "-K", key}, with_env);
    EXPECT_TRUE(result.rc == 0 && tsubakit::contains(result.out, "0000abc304"))
        << "a key is a byte string: a NUL inside does not truncate | "
        << result;

    staged = staging(root, "wide", {mods.at("wide")});
    with_env.env = env_for({staged});
    result = test.sum({"wide", file}, with_env);
    const auto lines = tsubakit::split_lines(result.out);
    const std::string line = lines.size() > 1 ? lines[1] : std::string{};
    std::string full;
    for (int i = 0; i < 16; ++i)
        full += "0123456789abcdef";
    EXPECT_TRUE(result.rc == 0 && tsubakit::starts_with(line, full))
        << "a digest of 256 characters fills the buffer and prints | "
        << result;

    staged = staging(root, "args", {mods.at("args")});
    const auto manifest = root / "args.sum";
    tsubakit::write(manifest, "0000abc60080  " + tsubakit::pstr(file) + "\n");
    with_env.env = env_for({staged});
    result = test.verify({"-u", "args", manifest, "-L", "128"}, with_env);
    const auto r_other =
        test.verify({"-u", "args", manifest, "-L", "5"}, with_env);
    EXPECT_TRUE(result.rc == 0 &&
                tsubakit::field(result.out, "Changed") == "0" &&
                tsubakit::field(r_other.out, "Changed") == "1")
        << "verify forwards provider switches and hashes again | " << result
        << " | " << r_other;
}

TEST_F(abi_test, one_scan)
{
    const auto &root = test.root();
    // "One scan per process" has no direct case: it was observed by counting
    // the "Error:" lines a failing module printed, but a module rejected
    // before its name symbol prints nothing at all, so that count can be zero
    // whatever the number of scans. dpf_instance::ins() is the only thing
    // keeping it at one.
    const auto file = tsubakit::write(root / "refused.txt", "hello\n");
    const auto staged = staging(root, "shadow_for_sum", {mods.at("shadow")});
    run_options with_env;
    with_env.env = env_for({staged});
    const auto result = test.sum({"sha256", file}, with_env);
    const std::string want =
        dpf_error(std::errc::file_exists, staged / module_file("shadow"),
                  "claims the built-in name \"sha256\"");
    EXPECT_TRUE(result.rc == 0 &&
                tsubakit::contains(result.err, "claims the built-in name") &&
                tsubakit::contains(result.out, " " + tsubakit::pstr(file)) &&
                result.err == want)
        << "a module claiming a built-in name is refused by sum | " << result;
}
} // namespace tsubakit::abi

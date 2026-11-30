// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland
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
void test_digest_crossing(test_instance &test,
                          const std::filesystem::path &root,
                          const std::filesystem::path &fails,
                          const std::filesystem::path &keyed,
                          const std::filesystem::path &wide,
                          const std::filesystem::path &args)
{
    tsubakit::section("A23-A26 The digest and the key cross as plain data");
    const auto good = tsubakit::write(root / "a23-good.txt", "hello\n");
    const auto bad = tsubakit::write(root / "a23-bad.txt", "hello\n");
    auto staged = staging(root, "fails", {fails});
    run_options with_env;
    with_env.env = env_for({staged});
    auto result = test.sum({"fails", good, bad}, with_env);
    check(
        test, "A23", "a non-zero errcode fails that file and only that file",
        result.rc == 1 &&
            tsubakit::contains(result.out, "<NONE>  " + tsubakit::pstr(bad)) &&
            tsubakit::field(result.out, "Failed") == "1" &&
            tsubakit::field(result.out, "Hashed") == "1" &&
            tsubakit::contains(result.out, "Permission denied"),
        result);

    const auto file = tsubakit::write(root / "a24.txt", "hello\n");
    const auto key = tsubakit::write(root / "a24.key", std::string("a\0bc", 4));
    staged = staging(root, "keyed", {keyed});
    with_env.env = env_for({staged});
    result = test.sum({"keyed", file, "-K", key}, with_env);
    check(test, "A24", "a key is a byte string: a NUL inside does not truncate",
          result.rc == 0 && tsubakit::contains(result.out, "0000abc304"),
          result);

    staged = staging(root, "wide", {wide});
    with_env.env = env_for({staged});
    result = test.sum({"wide", file}, with_env);
    const auto lines = tsubakit::split_lines(result.out);
    const std::string line = lines.size() > 1 ? lines[1] : std::string{};
    std::string full;
    for (int i = 0; i < 16; ++i)
        full += "0123456789abcdef";
    check(test, "A25", "a digest of 256 characters fills the buffer and prints",
          result.rc == 0 && tsubakit::starts_with(line, full), result,
          " len=" + std::to_string(line.size()));

    staged = staging(root, "args", {args});
    const auto manifest = root / "a26.sum";
    tsubakit::write(manifest, "0000abc60080  " + tsubakit::pstr(file) + "\n");
    with_env.env = env_for({staged});
    result = test.verify({"-u", "args", manifest, "-L", "128"}, with_env);
    const auto r2 = test.verify({"-u", "args", manifest, "-L", "5"}, with_env);
    check(test, "A26", "verify forwards provider switches and hashes again",
          result.rc == 0 && tsubakit::field(result.out, "Changed") == "0" &&
              tsubakit::field(r2.out, "Changed") == "1",
          result,
          " changed=" + tsubakit::field(result.out, "Changed") +
              " rc2=" + std::to_string(r2.rc) +
              " changed2=" + tsubakit::field(r2.out, "Changed"));
}

void test_one_scan(test_instance &test, const std::filesystem::path &root,
                   const std::filesystem::path &shadow,
                   const std::filesystem::path &keyed_no_check)
{
    // A27 and A28 watched for one scan per process by counting the "Error:"
    // lines a failing module printed. A module rejected before its name symbol
    // prints nothing at all, so that count can be zero whatever the number of
    // scans; dpf_instance::ins() is the only thing keeping it at one.
    (void)keyed_no_check;
    tsubakit::section("A29 A refused module does not stop sum");

    const auto file = tsubakit::write(root / "a29.txt", "hello\n");
    const auto staged = staging(root, "shadow_for_sum", {shadow});
    run_options with_env;
    with_env.env = env_for({staged});
    const auto result = test.sum({"sha256", file}, with_env);
    const std::string want =
        dpf_error(std::errc::file_exists, staged / module_file("shadow"),
                  "claims the built-in name \"sha256\"");
    check(test, "A29", "a module claiming a built-in name is refused by sum",
          result.rc == 0 &&
              tsubakit::contains(result.err, "claims the built-in name") &&
              tsubakit::contains(result.out, " " + tsubakit::pstr(file)) &&
              result.err == want,
          "err=" + result.err);
}
} // namespace tsubakit::abi

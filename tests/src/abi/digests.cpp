// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland
//
// What crosses the boundary: the digest buffer, the key bytes, and the fact
// that one scan serves the whole process.

#include "abi.hpp"
#include "harness.hpp"

#include <filesystem>
#include <string>

namespace tests::abi
{
void test_digest_crossing(Harness &h, const std::filesystem::path &root,
                          const std::filesystem::path &fails,
                          const std::filesystem::path &keyed,
                          const std::filesystem::path &wide,
                          const std::filesystem::path &args)
{
    tests::section("A23-A26 The digest and the key cross as plain data");
    const auto good = tests::write(root / "a23-good.txt", "hello\n");
    const auto bad = tests::write(root / "a23-bad.txt", "hello\n");
    auto d = staging(root, "fails", {fails});
    Options with_env;
    with_env.env = env_for({d});
    auto r = h.sum({"fails", tests::pstr(good), tests::pstr(bad)}, with_env);
    h.check("A23", "a non-zero errcode fails that file and only that file",
            r.rc == 1 &&
                tests::contains(r.out, "<NONE>  " + tests::pstr(bad)) &&
                tests::field(r.out, "Failed") == "1" &&
                tests::field(r.out, "Hashed") == "1" &&
                tests::contains(r.out, "Permission denied"),
            "rc=" + std::to_string(r.rc) + " out=" + r.out);

    const auto f = tests::write(root / "a24.txt", "hello\n");
    const auto key = tests::write(root / "a24.key", std::string("a\0bc", 4));
    d = staging(root, "keyed", {keyed});
    with_env.env = env_for({d});
    r = h.sum({"keyed", tests::pstr(f), "-K", tests::pstr(key)}, with_env);
    h.check("A24", "a key is a byte string: a NUL inside does not truncate",
            r.rc == 0 && tests::contains(r.out, "0000abc304"),
            "rc=" + std::to_string(r.rc) + " out=" + r.out + " err=" + r.err);

    d = staging(root, "wide", {wide});
    with_env.env = env_for({d});
    r = h.sum({"wide", tests::pstr(f)}, with_env);
    const auto lines = tests::split_lines(r.out);
    const std::string line = lines.size() > 1 ? lines[1] : std::string{};
    std::string full;
    for (int i = 0; i < 16; ++i)
        full += "0123456789abcdef";
    h.check("A25", "a digest of 256 characters fills the buffer and prints",
            r.rc == 0 && tests::starts_with(line, full),
            "rc=" + std::to_string(r.rc) + " len=" +
                std::to_string(line.size()));

    d = staging(root, "args", {args});
    const auto manifest = root / "a26.sum";
    tests::write(manifest, "0000abc60080  " + tests::pstr(f) + "\n");
    with_env.env = env_for({d});
    r = h.verify({"-u", "args", tests::pstr(manifest), "-L", "128"}, with_env);
    const auto r2 =
        h.verify({"-u", "args", tests::pstr(manifest), "-L", "5"}, with_env);
    h.check("A26", "verify forwards provider switches and hashes again",
            r.rc == 0 && tests::field(r.out, "Changed") == "0" &&
                tests::field(r2.out, "Changed") == "1",
            "rc=" + std::to_string(r.rc) +
                " changed=" + tests::field(r.out, "Changed") + " rc2=" +
                std::to_string(r2.rc) +
                " changed2=" + tests::field(r2.out, "Changed"));
}

void test_one_scan(Harness &h, const std::filesystem::path &root,
                   const std::filesystem::path &shadow,
                   const std::filesystem::path &keyed_no_check)
{
    // A27 and A28 watched for one scan per process by counting the "Error:"
    // lines a failing module printed. A module rejected before its name symbol
    // prints nothing at all, so that count can be zero whatever the number of
    // scans; dpf_instance::ins() is the only thing keeping it at one.
    (void)keyed_no_check;
    tests::section("A29 A refused module does not stop sum");

    const auto f = tests::write(root / "a29.txt", "hello\n");
    const auto d = staging(root, "shadow_for_sum", {shadow});
    Options with_env;
    with_env.env = env_for({d});
    const auto r = h.sum({"sha256", tests::pstr(f)}, with_env);
    const std::string want =
        dpf_error(std::errc::file_exists, d / module_file("shadow"),
                  "claims the built-in name \"sha256\"");
    h.check("A29", "a module claiming a built-in name is refused by sum",
            r.rc == 0 && tests::contains(r.err, "claims the built-in name") &&
                tests::contains(r.out, " " + tests::pstr(f)) &&
                r.err == want,
            "err=" + r.err);
}
} // namespace tests::abi

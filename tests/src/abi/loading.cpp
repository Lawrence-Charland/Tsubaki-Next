// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland
//
// Which files become providers, and what a module has to export to stay one.

#include "abi.hpp"
#include "harness.hpp"

#include <cctype>
#include <filesystem>
#include <string>
#include <vector>

namespace tests::abi
{
namespace
{
std::string upper(const std::string &text)
{
    std::string out = text;
    for (auto &c : out)
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return out;
}

std::vector<std::pair<std::string, std::string>>
env_of(const std::filesystem::path &dir)
{
    return env_for({dir});
}
} // namespace

void test_minimal_module(Harness &h, const std::filesystem::path &root,
                         const std::filesystem::path &plain)
{
    tests::section("A01-A03 The smallest module that works");
    const auto d = staging(root, "minimal", {plain});
    Options with_env;
    with_env.env = env_of(d);

    auto r = h.run({"-a"}, with_env);
    const auto row = provider_row(r.out, "plain");
    h.check("A01", "only a name and a checksum function are required to load",
            r.rc == 0 && row &&
                *row == std::vector<std::string>{
                            "NO", "NO", tests::pstr(d / module_file("plain"))},
            "rc=" + std::to_string(r.rc) + " err=" + r.err);

    r = h.run({"algo", "plain"}, with_env);
    const std::string want = "Source:     " +
                             tests::pstr(d / module_file("plain")) +
                             "\nNo information provided.\n";
    h.check("A01b", "a module without algo info still answers `algo`",
            r.rc == 0 && r.out == want,
            "rc=" + std::to_string(r.rc) + " out=" + r.out);

    const auto file = tests::write(root / "a01.txt", "hello\n");
    r = h.sum({"plain", tests::pstr(file)}, with_env);
    h.check("A01c", "the module's digest reaches the report",
            r.rc == 0 && tests::contains(r.out, "0000abc1"),
            "rc=" + std::to_string(r.rc) + " out=" + r.out + " err=" + r.err);
}

void test_key_switch(Harness &h, const std::filesystem::path &root,
                     const std::filesystem::path &unkeyed_false,
                     const std::filesystem::path &laxness)
{
    tests::section("A02-A03 A missing key switch means unkeyed");
    auto d = staging(root, "unkeyed_false", {unkeyed_false});
    Options with_env;
    with_env.env = env_of(d);
    auto r = h.run({"-a"}, with_env);
    const auto row = provider_row(r.out, "unkeyed_false");
    h.check("A02", "is_keyed() returning false needs no checker to load",
            r.rc == 0 && row && row->front() == "NO",
            "rc=" + std::to_string(r.rc) + " err=" + r.err);

    const auto f = tests::write(root / "a03.txt", "hello\n");
    d = staging(root, "laxness", {laxness});
    with_env.env = env_of(d);
    r = h.sum({"laxness", tests::pstr(f), "-k", "abcd"}, with_env);
    // The checker would reject every key; acceptance proves it was not called,
    // and the 00 shows the key was not handed over either.
    h.check("A03", "an unkeyed module's checker is never consulted",
            r.rc == 0 && tests::contains(r.out, "0000abc200") &&
                tests::contains(r.err, "doesn't need key"),
            "rc=" + std::to_string(r.rc) + " out=" + r.out + " err=" + r.err);
}

void test_keyed_module(Harness &h, const std::filesystem::path &root,
                       const std::filesystem::path &keyed,
                       const std::filesystem::path &keyed_no_check)
{
    tests::section("A04-A05 A keyed module and its checker");
    auto d = staging(root, "keyed_no_check", {keyed_no_check});
    Options with_env;
    with_env.env = env_of(d);
    auto r = h.run({"-a"}, with_env);
    const std::string want = dpf_error(
        std::errc::executable_format_error, d / module_file("keyed_no_check"),
        "does not export every required symbol");
    h.check("A04", "is_keyed() true without a checker fails the load loudly",
            r.rc == 0 && r.err == want &&
                !tests::contains(r.out, "Dynamic providers"),
            "rc=" + std::to_string(r.rc) + " err=" + r.err);

    r = h.sum({"keyed_no_check", tests::pstr(root / "a04.txt")}, with_env);
    h.check("A04b", "the refused module is not reachable by name",
            r.rc == 64 &&
                tests::contains(r.err, "unknown algorithm: \"keyed_no_check\""),
            "rc=" + std::to_string(r.rc) + " err=" + r.err);

    const auto f = tests::write(root / "a05.txt", "hello\n");
    d = staging(root, "keyed", {keyed});
    with_env.env = env_of(d);
    r = h.run({"-a"}, with_env);
    const auto row = provider_row(r.out, "keyed");
    h.check("A05", "a keyed module is listed as KEYED YES",
            row && row->front() == "YES",
            "row=" + (row ? tests::join(*row, " ") : "missing"));

    r = h.sum({"keyed", tests::pstr(f)}, with_env);
    h.check("A05b", "a keyed module asks for a key like a built-in one",
            r.rc == 64 && tests::contains(r.err, "\"keyed\" needs a key."),
            "rc=" + std::to_string(r.rc) + " err=" + r.err);

    r = h.sum({"keyed", tests::pstr(f), "-k", "abcde"}, with_env);
    h.check("A05c", "the module's checker decides whether a key is acceptable",
            r.rc == 64 && tests::contains(r.err, "not valid for algorithm"),
            "rc=" + std::to_string(r.rc) + " err=" + r.err);

    r = h.sum({"keyed", tests::pstr(f), "-k", "abcd"}, with_env);
    h.check("A05d", "an accepted key reaches the checksum function",
            r.rc == 0 && tests::contains(r.out, "0000abc304"),
            "rc=" + std::to_string(r.rc) + " out=" + r.out + " err=" + r.err);
}

void test_builtin_shadow(Harness &h, const std::filesystem::path &root,
                         const std::filesystem::path &shadow)
{
    tests::section("A06 A module cannot shadow a built-in name");
    const auto d = staging(root, "shadow", {shadow});
    Options with_env;
    with_env.env = env_of(d);
    auto r = h.run({"-a"}, with_env);
    const std::string want =
        dpf_error(std::errc::file_exists, d / module_file("shadow"),
                  "claims the built-in name \"sha256\"");
    h.check("A06", "a module claiming sha256 is refused at load",
            r.rc == 0 && r.err == want &&
                !tests::contains(r.out, "Dynamic providers"),
            "rc=" + std::to_string(r.rc) + " err=" + r.err);

    r = h.run({"algo", "sha256"}, with_env);
    h.check("A06b", "sha256 still resolves to the built-in algorithm",
            r.rc == 0 && tests::starts_with(r.out, "Source:     built-in\n"),
            "rc=" + std::to_string(r.rc) + " out=" + r.out.substr(0, 40));
}

void test_scan(Harness &h, const std::filesystem::path &root,
               const std::filesystem::path &plain,
               const std::filesystem::path &dupe_a,
               const std::filesystem::path &dupe_b)
{
    tests::section("A07-A10 How the scan walks directories");
    const auto f = tests::write(root / "a07.txt", "hello\n");
    const auto first = staging(root, "dupe_first", {dupe_a});
    const auto second = staging(root, "dupe_second", {dupe_b});

    Options with_env;
    with_env.env = env_for({first, second});
    auto r = h.sum({"dupe", tests::pstr(f)}, with_env);
    h.check("A07", "the first directory in the variable wins a duplicate",
            r.rc == 0 && tests::contains(r.out, "0000d00a"),
            "rc=" + std::to_string(r.rc) + " out=" + r.out);

    with_env.env = env_for({second, first});
    r = h.sum({"dupe", tests::pstr(f)}, with_env);
    h.check("A07b", "reversing the order reverses the winner",
            r.rc == 0 && tests::contains(r.out, "0000d00b"),
            "rc=" + std::to_string(r.rc) + " out=" + r.out);

    const auto d = root / "load" / "extensions";
    std::filesystem::create_directories(d);
    const auto keep = std::filesystem::copy_options::overwrite_existing;
    std::filesystem::copy_file(plain, d / module_file("plain"), keep);
    std::filesystem::copy_file(plain, d / ("libx" + std::string(ext) + ".1"),
                               keep);
    std::filesystem::copy_file(plain, d / ("x" + upper(ext)), keep);
    with_env.env = env_of(d);
    r = h.run({"-a"}, with_env);
    const int want_count = windows ? 2 : 1;
    const bool upper_seen = tests::contains(r.out, "x" + upper(ext));
    const auto count = loaded_count(r.out);
    h.check("A08",
            windows ? "a .dll extension matches in any case on Windows"
                    : "only an extension of exactly .so is loaded",
            r.rc == 0 && count && *count == want_count &&
                upper_seen == windows,
            "rc=" + std::to_string(r.rc) + " count=" +
                std::to_string(count.value_or(-1)));

    const auto garbage = root / "load" / "garbage";
    std::filesystem::create_directories(garbage);
    tests::write(garbage / module_file("garbage"), "not an object file\n");
    std::filesystem::copy_file(plain, garbage / module_file("plain"), keep);
    with_env.env = env_of(garbage);
    r = h.run({"-a"}, with_env);
    const auto garbage_count = loaded_count(r.out);
    h.check("A09",
            std::string("a ") + ext + " that is not loadable is skipped "
                                     "silently",
            r.rc == 0 && r.err.empty() && garbage_count && *garbage_count == 1,
            "rc=" + std::to_string(r.rc) + " err=" + r.err);

    with_env.env = env_for({root / "no-such-dir", root / "load" / "minimal"});
    r = h.run({"-a"}, with_env);
    const auto minimal_count = loaded_count(r.out);
    h.check("A10", "a path that is not a directory is reported, not fatal",
            r.rc == 0 && tests::contains(r.err, "cannot access directory") &&
                minimal_count && *minimal_count == 1,
            "rc=" + std::to_string(r.rc) + " err=" + r.err);
}
} // namespace tests::abi

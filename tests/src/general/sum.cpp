// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "harness.hpp"
#include "support.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <ostream>
#include <sstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#if !defined(_WIN32)
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace tests::general
{
// ---------------------------------------------------------------- 01-02

void test_basic(tests::Harness &h, const std::filesystem::path &root)
{
    tests::section("01-02 Basic checksums");
    const auto fx = root / "t1";
    tests::write(fx / "a.txt", "hello\n");
    tests::write(fx / "empty", "");
    tests::write(fx / "sub" / "with space.txt", "x\n");
    tests::write(fx / "sub" / "deep" / "a=b.txt", "y\n");
    tests::write(fx / "sub" / "deep" / "big.bin", random_bytes(100000));

    std::string name = "output matches sha256sum line by line "
                       "(subdirectory/empty file/space name/= name)";
    const auto r = h.sum({"sha256", tests::pstr(fx)});
    std::vector<std::string> got;
    for (const auto &line : tests::result_lines(r.out))
    {
        const auto [checksum, path] = head_tail(line);
        got.push_back(checksum + "\n" + path);
    }
    std::vector<std::string> want;
    for (const auto &entry :
         std::filesystem::recursive_directory_iterator(fx))
    {
        if (!entry.is_regular_file())
            continue;
        want.push_back(tests::digest(entry.path()) + "\n" +
                       tests::pstr(entry.path()));
    }
    h.check("01", name,
            r.rc == 0 && sorted(got) == sorted(want),
            "rc=" + std::to_string(r.rc));

    name = "empty input: all four counters 0, exit 0";
    const auto empty_run = h.sum({"sha256"});
    h.check("02", name,
            empty_run.rc == 0 &&
                tests::field(empty_run.out, "Processed") == "0" &&
                tests::field(empty_run.out, "Hashed") == "0" &&
                tests::field(empty_run.out, "Failed") == "0" &&
                tests::field(empty_run.out, "Not hashed") == "0" &&
                tests::field(empty_run.out, "Errors") == "0",
            "rc=" + std::to_string(empty_run.rc) +
                " processed=" + tests::field(empty_run.out, "Processed") +
                " errors=" + tests::field(empty_run.out, "Errors"));
}

// ---------------------------------------------------------------- 03

void test_excludes(tests::Harness &h, const std::filesystem::path &root)
{
    tests::section("03 Exclude semantics");
    const auto fx = root / "t3";
    tests::write(fx / "b" / "in_b.txt", "1\n");
    tests::write(fx / "bc" / "in_bc.txt", "2\n");
    const std::string name = "-e /a/b does not also exclude /a/bc";
    const auto r =
        h.sum({"sha256", tests::pstr(fx), "-e", tests::pstr(fx / "b")});
    h.check("03", name,
            r.rc == 0 && tests::count_results(r.out) == 1 &&
                tests::contains(r.out, tests::pstr(fx / "bc" / "in_bc.txt")),
            "rc=" + std::to_string(r.rc) +
                " lines=" + std::to_string(tests::count_results(r.out)));
}

// ---------------------------------------------------------------- 04-05

void test_lists(tests::Harness &h, const std::filesystem::path &root)
{
    tests::section("04-05 List round-trips");
    const auto fx = root / "t4";
    const auto a = tests::write(fx / "a.txt", "hello\n");
    const auto keep = root / "keep.list";
    tests::write(keep, tests::digest(a) + " " + tests::pstr(a) + "\n");
    std::string name =
        "<checksum> <path> line only prints # Kept: and stays out of the counts";
    auto r = h.sum({"sha256", "-l", tests::pstr(keep)});
    h.check("04", name,
            r.rc == 0 && tests::field(r.out, "Processed") == "0" &&
                tests::contains(r.out, "# Kept: " + tests::pstr(a)),
            "rc=" + std::to_string(r.rc) +
                " processed=" + tests::field(r.out, "Processed"));

    const auto fx5 = root / "t5";
    tests::write(fx5 / "one.txt", "a\n");
    tests::write(fx5 / "sub" / "two.txt", "b\n");
    name = "a <NONE> line is rehashed after being fed back, matching a "
           "direct run";
    const auto r_none = h.sum({"none", tests::pstr(fx5)});
    const auto manifest = root / "none.txt";
    tests::write(manifest, r_none.out);
    const auto r_refeed = h.sum({"sha256", "-l", tests::pstr(manifest)});
    const auto r_direct = h.sum({"sha256", tests::pstr(fx5)});
    h.check("05", name,
            sorted(tests::result_lines(r_refeed.out)) ==
                    sorted(tests::result_lines(r_direct.out)) &&
                tests::field(r_refeed.out, "Hashed") == "2",
            "the fed-back result differs from a direct run");
}

// ---------------------------------------------------------------- 06-07

void test_error_paths(tests::Harness &h, const std::filesystem::path &root)
{
    tests::section("06-07 Error paths");
    const auto fx = root / "t6";
    const auto d = fx / "d";
    tests::write(d / "f.txt", "x\n");
    const auto dir_list = root / "dir.list";
    tests::write(dir_list, "<NONE> " + tests::pstr(d) + "\n");

    std::string name =
        "a directory in a list: no output line, Errors always 1, exit 1 "
        "(20 runs)";
    int broken = 0;
    for (int i = 0; i < 20; ++i)
    {
        const auto r = h.sum({"sha256", "-l", tests::pstr(dir_list)});
        if (r.rc != 1 || tests::field(r.out, "Errors") != "1" ||
            tests::count_results(r.out) != 0)
            ++broken;
    }
    h.regression("06", name, broken,
                 "regression (defect A): " + std::to_string(broken) +
                     " of 20 runs lost the error or exited 0. Draining a "
                     "child stream in place and then dropping it races the "
                     "errors other threads are still writing into it");

    name = "a missing path: Errors always 1, Failed 0, exit 1 (20 runs)";
    broken = 0;
    for (int i = 0; i < 20; ++i)
    {
        const auto r = h.sum({"sha256", tests::pstr(root) + "/does-not-exist-" +
                                            std::to_string(i)});
        if (r.rc != 1 || tests::field(r.out, "Errors") != "1" ||
            tests::field(r.out, "Failed") != "0")
            ++broken;
    }
    h.regression("07", name, broken,
                 "regression (defect A): " + std::to_string(broken) +
                     " of 20 runs lost the error or exited 0 (same source as "
                     "06)");
}

// ---------------------------------------------------------------- 08-09

void test_algorithms_and_streams(tests::Harness &h,
                                 const std::filesystem::path &root)
{
    tests::section("08-09 Algorithms and streams");
    const auto fx = root / "t8";
    tests::write(fx / "1.txt", "a\n");
    tests::write(fx / "2.txt", "b\n");
    tests::write(fx / "3.txt", "c\n");
    std::string name = "none: every line is <NONE>, Hashed 0, Not hashed 3";
    auto r = h.sum({"none", tests::pstr(fx)});
    const auto none_lines = lines_starting_with(r.out, "<NONE> ");
    h.check("08", name,
            r.rc == 0 && none_lines.size() == 3 &&
                tests::field(r.out, "Hashed") == "0" &&
                tests::field(r.out, "Not hashed") == "3",
            "rc=" + std::to_string(r.rc) +
                " none_lines=" + std::to_string(none_lines.size()) +
                " not_hashed=" + tests::field(r.out, "Not hashed"));

    const auto fx9 = root / "t9";
    const auto d = fx9 / "d";
    tests::write(d / "f.txt", "x\n");
    name = "a list source that fails to read must exit non-zero (regression "
           "guard)";
    r = h.sum({"sha256", "-l", tests::pstr(d)});
    if (r.rc != 0)
        h.xpass("09", name);
    else
        h.xfail("09", name,
                "regression (defect B): rc=0 with Processed=" +
                    tests::field(r.out, "Processed") + " and Errors=" +
                    tests::field(r.out, "Errors") +
                    ". listscanner treated the I/O error as EOF");
}

// ---------------------------------------------------------------- 10-11

void test_paths_and_report(tests::Harness &h,
                           const std::filesystem::path &root)
{
    tests::section("10-11 Paths and report");
    const auto fx = root / "t10" / "w";
    tests::write(fx / "#hash.txt", "a\n");
    tests::write(fx / "a b.txt", "b\n");
    tests::write(fx / "a=b.txt", "c\n");
    std::string name = "paths containing #, a space and = are all handled";
    auto r = h.sum({"sha256", tests::pstr(fx)});
    h.check("10", name,
            r.rc == 0 && tests::count_results(r.out) == 3 &&
                tests::contains(r.out, "/#hash.txt") &&
                tests::contains(r.out, "/a b.txt") &&
                tests::contains(r.out, "/a=b.txt"),
            "rc=" + std::to_string(r.rc) +
                " lines=" + std::to_string(tests::count_results(r.out)));

    const auto fx11 = root / "t11" / "d";
    tests::write(fx11 / "f.txt", "x\n");
    name = "the report block starts with # and carries the right Algorithm";
    r = h.sum({"sha256", tests::pstr(fx11)});
    std::vector<std::string> stray;
    for (const auto &line : tests::split_lines(r.out))
    {
        if (line.empty() || tests::starts_with(line, "#") ||
            tests::starts_with(line, "<NONE> "))
            continue;
        const auto [head, tail] = head_tail(line);
        const bool hex = head.size() == 64 &&
                         head.find_first_not_of("0123456789abcdef") ==
                             std::string::npos;
        if (hex && !tail.empty() && line.size() > 64 && line[64] == ' ')
            continue;
        stray.push_back(line);
    }
    h.check("11", name,
            r.rc == 0 && tests::field(r.out, "Algorithm") == "sha256" &&
                stray.empty(),
            "unexpected lines: " + (stray.empty() ? "" : stray.front()));
}
} // namespace tests::general

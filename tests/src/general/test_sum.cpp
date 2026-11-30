// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "test_harness.hpp"
#include "test_support.hpp"
#include "test_utilities.hpp"

#include <filesystem>
#include <string>
#include <vector>

#if !defined(_WIN32)
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace tsubakit::general
{
// ---------------------------------------------------------------- 01-02

void test_basic(tsubakit::test_instance &test,
                const std::filesystem::path &root)
{
    tsubakit::section("01-02 Basic checksums");
    const auto fx = root / "t1";
    tsubakit::write(fx / "a.txt", "hello\n");
    tsubakit::write(fx / "empty", "");
    tsubakit::write(fx / "sub" / "with space.txt", "x\n");
    tsubakit::write(fx / "sub" / "deep" / "a=b.txt", "y\n");
    tsubakit::write(fx / "sub" / "deep" / "big.bin", random_bytes(100000));

    std::string name = "output matches sha256sum line by line "
                       "(subdirectory/empty file/space name/= name)";
    const auto result = test.sum({"sha256", fx});
    std::vector<std::string> got;
    for (const auto &line : tsubakit::result_lines(result.out))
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
        want.push_back(tsubakit::digest(entry.path()) + "\n" +
                       tsubakit::pstr(entry.path()));
    }
    check(test, "01", name, result.rc == 0 && sorted(got) == sorted(want),
          result);

    name = "empty input: all four counters 0, exit 0";
    const auto empty_run = test.sum({"sha256"});
    check(test, "02", name,
          empty_run.rc == 0 &&
              tsubakit::field(empty_run.out, "Processed") == "0" &&
              tsubakit::field(empty_run.out, "Hashed") == "0" &&
              tsubakit::field(empty_run.out, "Failed") == "0" &&
              tsubakit::field(empty_run.out, "Not hashed") == "0" &&
              tsubakit::field(empty_run.out, "Errors") == "0",
          empty_run,
          " processed=" + tsubakit::field(empty_run.out, "Processed") +
              " errors=" + tsubakit::field(empty_run.out, "Errors"));
}

// ---------------------------------------------------------------- 03

void test_excludes(tsubakit::test_instance &test,
                   const std::filesystem::path &root)
{
    tsubakit::section("03 Exclude semantics");
    const auto fx = root / "t3";
    tsubakit::write(fx / "b" / "in_b.txt", "1\n");
    tsubakit::write(fx / "bc" / "in_bc.txt", "2\n");
    const std::string name = "-e /a/b does not also exclude /a/bc";
    const auto result = test.sum({"sha256", fx, "-e", fx / "b"});
    check(test, "03", name,
          result.rc == 0 && tsubakit::count_results(result.out) == 1 &&
              tsubakit::contains(result.out,
                                 tsubakit::pstr(fx / "bc" / "in_bc.txt")),
          result,
          " lines=" + std::to_string(tsubakit::count_results(result.out)));
}

// ---------------------------------------------------------------- 04-05

void test_lists(tsubakit::test_instance &test,
                const std::filesystem::path &root)
{
    tsubakit::section("04-05 List round-trips");
    const auto fx = root / "t4";
    const auto file_a = tsubakit::write(fx / "a.txt", "hello\n");
    const auto keep = root / "keep.list";
    tsubakit::write(keep, tsubakit::digest(file_a) + " " +
                              tsubakit::pstr(file_a) + "\n");
    std::string name =
        "<checksum> <path> line only prints # Kept: and stays out of the counts";
    auto result = test.sum({"sha256", "-l", keep});
    check(
        test, "04", name,
        result.rc == 0 && tsubakit::field(result.out, "Processed") == "0" &&
            tsubakit::contains(result.out, "# Kept: " + tsubakit::pstr(file_a)),
        result, " processed=" + tsubakit::field(result.out, "Processed"));

    const auto fx5 = root / "t5";
    tsubakit::write(fx5 / "one.txt", "a\n");
    tsubakit::write(fx5 / "sub" / "two.txt", "b\n");
    name = "a <NONE> line is rehashed after being fed back, matching a "
           "direct run";
    const auto r_none = test.sum({"none", fx5});
    const auto manifest = root / "none.txt";
    tsubakit::write(manifest, r_none.out);
    const auto r_refeed = test.sum({"sha256", "-l", manifest});
    const auto r_direct = test.sum({"sha256", fx5});
    check(test, "05", name,
          sorted(tsubakit::result_lines(r_refeed.out)) ==
                  sorted(tsubakit::result_lines(r_direct.out)) &&
              tsubakit::field(r_refeed.out, "Hashed") == "2",
          "the fed-back result differs from a direct run");
}

// ---------------------------------------------------------------- 06-07

void test_error_paths(tsubakit::test_instance &test,
                      const std::filesystem::path &root)
{
    tsubakit::section("06-07 Error paths");
    const auto fx = root / "t6";
    const auto staged = fx / "d";
    tsubakit::write(staged / "f.txt", "x\n");
    const auto dir_list = root / "dir.list";
    tsubakit::write(dir_list, "<NONE> " + tsubakit::pstr(staged) + "\n");

    std::string name =
        "a directory in a list: no output line, Errors always 1, exit 1 "
        "(20 runs)";
    int broken = 0;
    for (int i = 0; i < 20; ++i)
    {
        const auto result = test.sum({"sha256", "-l", dir_list});
        if (result.rc != 1 || tsubakit::field(result.out, "Errors") != "1" ||
            tsubakit::count_results(result.out) != 0)
            ++broken;
    }
    regression(test, "06", name, broken,
               "regression (defect A): " + std::to_string(broken) +
                   " of 20 runs lost the error or exited 0. Draining a "
                   "child stream in place and then dropping it races the "
                   "errors other threads are still writing into it");

    name = "a missing path: Errors always 1, Failed 0, exit 1 (20 runs)";
    broken = 0;
    for (int i = 0; i < 20; ++i)
    {
        const auto result =
            test.sum({"sha256", tsubakit::pstr(root) + "/does-not-exist-" +
                                    std::to_string(i)});
        if (result.rc != 1 || tsubakit::field(result.out, "Errors") != "1" ||
            tsubakit::field(result.out, "Failed") != "0")
            ++broken;
    }
    regression(test, "07", name, broken,
               "regression (defect A): " + std::to_string(broken) +
                   " of 20 runs lost the error or exited 0 (same source as "
                   "06)");
}

// ---------------------------------------------------------------- 08-09

void test_algorithms_and_streams(tsubakit::test_instance &test,
                                 const std::filesystem::path &root)
{
    tsubakit::section("08-09 Algorithms and streams");
    const auto fx = root / "t8";
    tsubakit::write(fx / "1.txt", "a\n");
    tsubakit::write(fx / "2.txt", "b\n");
    tsubakit::write(fx / "3.txt", "c\n");
    std::string name = "none: every line is <NONE>, Hashed 0, Not hashed 3";
    auto result = test.sum({"none", fx});
    const auto none_lines = lines_starting_with(result.out, "<NONE> ");
    check(test, "08", name,
          result.rc == 0 && none_lines.size() == 3 &&
              tsubakit::field(result.out, "Hashed") == "0" &&
              tsubakit::field(result.out, "Not hashed") == "3",
          result,
          " none_lines=" + std::to_string(none_lines.size()) +
              " not_hashed=" + tsubakit::field(result.out, "Not hashed"));

    const auto fx9 = root / "t9";
    const auto staged = fx9 / "d";
    tsubakit::write(staged / "f.txt", "x\n");
    name = "a list source that fails to read must exit non-zero (regression "
           "guard)";
    result = test.sum({"sha256", "-l", staged});
    regression(test, "09", name, result.rc == 0 ? 1 : 0,
               "regression (defect B): rc=0 with Processed=" +
                   tsubakit::field(result.out, "Processed") +
                   " and Errors=" + tsubakit::field(result.out, "Errors") +
                   ". listscanner treated the I/O error as EOF");
}

// ---------------------------------------------------------------- 10-11

void test_paths_and_report(tsubakit::test_instance &test,
                           const std::filesystem::path &root)
{
    tsubakit::section("10-11 Paths and report");
    const auto fx = root / "t10" / "w";
    tsubakit::write(fx / "#hash.txt", "a\n");
    tsubakit::write(fx / "a b.txt", "b\n");
    tsubakit::write(fx / "a=b.txt", "c\n");
    std::string name = "paths containing #, a space and = are all handled";
    auto result = test.sum({"sha256", fx});
    check(test, "10", name,
          result.rc == 0 && tsubakit::count_results(result.out) == 3 &&
              tsubakit::contains(result.out, "/#hash.txt") &&
              tsubakit::contains(result.out, "/a b.txt") &&
              tsubakit::contains(result.out, "/a=b.txt"),
          result,
          " lines=" + std::to_string(tsubakit::count_results(result.out)));

    const auto fx11 = root / "t11" / "d";
    tsubakit::write(fx11 / "f.txt", "x\n");
    name = "the report block starts with # and carries the right Algorithm";
    result = test.sum({"sha256", fx11});
    std::vector<std::string> stray;
    for (const auto &line : tsubakit::split_lines(result.out))
    {
        if (line.empty() || tsubakit::starts_with(line, "#") ||
            tsubakit::starts_with(line, "<NONE> "))
            continue;
        const auto [head, tail] = head_tail(line);
        const bool hex = head.size() == 64 &&
                         head.find_first_not_of("0123456789abcdef") ==
                             std::string::npos;
        if (hex && !tail.empty() && line.size() > 64 && line[64] == ' ')
            continue;
        stray.push_back(line);
    }
    check(test, "11", name,
          result.rc == 0 &&
              tsubakit::field(result.out, "Algorithm") == "sha256" &&
              stray.empty(),
          "unexpected lines: " + (stray.empty() ? "" : stray.front()));
}
} // namespace tsubakit::general

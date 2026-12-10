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
// ------------------------------------------------ Basic checksums

void test_basic(tsubakit::test_instance &test)
{
    const auto &root = test.root();
    test_label label("SUM");
    tsubakit::section("Basic checksums");
    const auto fx = root / "basic";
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
    check(test, ++label, name, result.rc == 0 && sorted(got) == sorted(want),
          result);

    name = "empty input: all four counters 0, exit 0";
    const auto empty_run = test.sum({"sha256"});
    check(test, ++label, name,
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

// ------------------------------------------------ Exclude semantics

void test_excludes(tsubakit::test_instance &test)
{
    const auto &root = test.root();
    test_label label("EXCLUDE");
    tsubakit::section("Exclude semantics");
    const auto fx = root / "excludes";
    tsubakit::write(fx / "b" / "in_b.txt", "1\n");
    tsubakit::write(fx / "bc" / "in_bc.txt", "2\n");
    const std::string name = "-e /a/b does not also exclude /a/bc";
    const auto result = test.sum({"sha256", fx, "-e", fx / "b"});
    check(test, ++label, name,
          result.rc == 0 && tsubakit::count_results(result.out) == 1 &&
              tsubakit::contains(result.out,
                                 tsubakit::pstr(fx / "bc" / "in_bc.txt")),
          result,
          " lines=" + std::to_string(tsubakit::count_results(result.out)));
}

// ------------------------------------------------ List round-trips

void test_lists(tsubakit::test_instance &test)
{
    const auto &root = test.root();
    test_label label("LIST");
    tsubakit::section("List round-trips");
    const auto fx = root / "lists";
    const auto file_a = tsubakit::write(fx / "a.txt", "hello\n");
    const auto keep = root / "keep.list";
    tsubakit::write(keep, tsubakit::digest(file_a) + " " +
                              tsubakit::pstr(file_a) + "\n");
    std::string name =
        "<checksum> <path> line only prints # Kept: and stays out of the counts";
    auto result = test.sum({"sha256", "-l", keep});
    check(
        test, ++label, name,
        result.rc == 0 && tsubakit::field(result.out, "Processed") == "0" &&
            tsubakit::contains(result.out, "# Kept: " + tsubakit::pstr(file_a)),
        result, " processed=" + tsubakit::field(result.out, "Processed"));

    // The pair is one synchronized write. The kept line sits between two runs
    // of hashed lines so that other emissions are in flight around it: with it
    // first, nothing is queued yet and a split write can never be caught.
    const std::string kept_line =
        tsubakit::digest(file_a) + " " + tsubakit::pstr(file_a);
    const std::string pair =
        "# Kept: " + tsubakit::pstr(file_a) + "\n" + kept_line;
    const auto bulk = fx / "adjacent";
    std::string text;
    for (int i = 0; i < 100; ++i)
    {
        if (i == 50)
            text += kept_line + "\n";
        const auto f = tsubakit::write(
            bulk / ("f" + std::to_string(i) + ".txt"),
            "r" + std::to_string(i) + "\n");
        text += "<NONE> " + tsubakit::pstr(f) + "\n";
    }
    const auto adjacent_list = root / "adjacent.list";
    tsubakit::write(adjacent_list, text);

    name = "the # Kept: comment stays directly above its line while 100 "
           "other files are hashed around it";
    bool adjacent = true;
    std::string why;
    for (int round = 0; round < 40 && adjacent; ++round)
    {
        const auto r = test.sum({"sha256", "-l", adjacent_list, "-t", "8"});
        adjacent = r.rc == 0 && tsubakit::field(r.out, "Hashed") == "100" &&
                   count_of(r.out, pair) == 1;
        if (!adjacent)
            why = " round=" + std::to_string(round) +
                  " hashed=" + tsubakit::field(r.out, "Hashed");
    }
    check(test, ++label, name, adjacent, why);

    const auto fx_none = root / "none";
    tsubakit::write(fx_none / "one.txt", "a\n");
    tsubakit::write(fx_none / "sub" / "two.txt", "b\n");
    name = "a <NONE> line is rehashed after being fed back, matching a "
           "direct run";
    const auto r_none = test.sum({"none", fx_none});
    const auto manifest = root / "none.txt";
    tsubakit::write(manifest, r_none.out);
    const auto r_refeed = test.sum({"sha256", "-l", manifest});
    const auto r_direct = test.sum({"sha256", fx_none});
    check(test, ++label, name,
          sorted(tsubakit::result_lines(r_refeed.out)) ==
                  sorted(tsubakit::result_lines(r_direct.out)) &&
              tsubakit::field(r_refeed.out, "Hashed") == "2",
          "the fed-back result differs from a direct run");
}

// ------------------------------------------------ Error paths

void test_error_paths(tsubakit::test_instance &test)
{
    const auto &root = test.root();
    test_label label("ERROR");
    tsubakit::section("Error paths");
    const auto fx = root / "error-paths";
    const auto staged = fx / "d";
    tsubakit::write(staged / "f.txt", "x\n");
    const auto dir_list = root / "dir.list";
    tsubakit::write(dir_list, "<NONE> " + tsubakit::pstr(staged) + "\n");

    std::string name =
        "a directory in a list: no output line, Errors 1, exit 1";
    const auto r_dir = test.sum({"sha256", "-l", dir_list});
    check(test, ++label, name,
          r_dir.rc == 1 && tsubakit::field(r_dir.out, "Errors") == "1" &&
              tsubakit::count_results(r_dir.out) == 0,
          r_dir);

    name = "a missing path: Errors 1, Failed 0, exit 1";
    const auto r_missing =
        test.sum({"sha256", tsubakit::pstr(root) + "/does-not-exist"});
    check(test, ++label, name,
          r_missing.rc == 1 &&
              tsubakit::field(r_missing.out, "Errors") == "1" &&
              tsubakit::field(r_missing.out, "Failed") == "0",
          r_missing);
}

// ------------------------------------------------ Algorithms and streams

void test_algorithms_and_streams(tsubakit::test_instance &test)
{
    const auto &root = test.root();
    test_label label("ALGO");
    tsubakit::section("Algorithms and streams");
    const auto fx = root / "algorithms";
    tsubakit::write(fx / "1.txt", "a\n");
    tsubakit::write(fx / "2.txt", "b\n");
    tsubakit::write(fx / "3.txt", "c\n");
    std::string name = "none: every line is <NONE>, Hashed 0, Not hashed 3";
    auto result = test.sum({"none", fx});
    const auto none_lines = lines_starting_with(result.out, "<NONE> ");
    check(test, ++label, name,
          result.rc == 0 && none_lines.size() == 3 &&
              tsubakit::field(result.out, "Hashed") == "0" &&
              tsubakit::field(result.out, "Not hashed") == "3",
          result,
          " none_lines=" + std::to_string(none_lines.size()) +
              " not_hashed=" + tsubakit::field(result.out, "Not hashed"));

    const auto fx_bad_list = root / "bad-list";
    const auto staged = fx_bad_list / "d";
    tsubakit::write(staged / "f.txt", "x\n");
    name = "a list source that fails to read must exit non-zero";
    result = test.sum({"sha256", "-l", staged});
    check(test, ++label, name, result.rc != 0, result,
          " Processed=" + tsubakit::field(result.out, "Processed") +
              " Errors=" + tsubakit::field(result.out, "Errors"));
}

// ------------------------------------------------ Paths and report

void test_paths_and_report(tsubakit::test_instance &test)
{
    const auto &root = test.root();
    test_label label("PATH");
    tsubakit::section("Paths and report");
    const auto fx = root / "path-forms" / "w";
    tsubakit::write(fx / "#hash.txt", "a\n");
    tsubakit::write(fx / "a b.txt", "b\n");
    tsubakit::write(fx / "a=b.txt", "c\n");
    std::string name = "paths containing #, a space and = are all handled";
    auto result = test.sum({"sha256", fx});
    check(test, ++label, name,
          result.rc == 0 && tsubakit::count_results(result.out) == 3 &&
              tsubakit::contains(result.out, "/#hash.txt") &&
              tsubakit::contains(result.out, "/a b.txt") &&
              tsubakit::contains(result.out, "/a=b.txt"),
          result,
          " lines=" + std::to_string(tsubakit::count_results(result.out)));

    const auto fx_report = root / "report" / "d";
    tsubakit::write(fx_report / "f.txt", "x\n");
    name = "the report block starts with # and carries the right Algorithm";
    result = test.sum({"sha256", fx_report});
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
    check(test, ++label, name,
          result.rc == 0 &&
              tsubakit::field(result.out, "Algorithm") == "sha256" &&
              stray.empty(),
          "unexpected lines: " + (stray.empty() ? "" : stray.front()));
}
} // namespace tsubakit::general

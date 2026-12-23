// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland
// Assisted by DeepSeek.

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
TEST_F(general_test, basic_checksums)
{
    const auto &root = test.root();
    const auto fx = root / "basic";
    tsubakit::write(fx / "a.txt", "hello\n");
    tsubakit::write(fx / "empty", "");
    tsubakit::write(fx / "sub" / "with space.txt", "x\n");
    tsubakit::write(fx / "sub" / "deep" / "a=b.txt", "y\n");
    tsubakit::write(fx / "sub" / "deep" / "big.bin", random_bytes(100000));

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
    EXPECT_TRUE(result.rc == 0 && sorted(got) == sorted(want))
        << "output matches sha256sum line by line "
           "(subdirectory/empty file/space name/= name) | "
        << result;

    const auto empty_run = test.sum({"sha256"});
    EXPECT_TRUE(tsubakit::report_matches(empty_run, 0,
                                         {{"Processed", "0"},
                                          {"Hashed", "0"},
                                          {"Failed", "0"},
                                          {"Not hashed", "0"},
                                          {"Errors", "0"}}))
        << "empty input: all four counters 0, exit 0 | " << empty_run;
}

TEST_F(general_test, exclude_semantics)
{
    const auto &root = test.root();
    const auto fx = root / "excludes";
    tsubakit::write(fx / "b" / "in_b.txt", "1\n");
    tsubakit::write(fx / "bc" / "in_bc.txt", "2\n");
    const auto result = test.sum({"sha256", fx, "-e", fx / "b"});
    EXPECT_TRUE(result.rc == 0 && tsubakit::count_results(result.out) == 1 &&
                tsubakit::contains(result.out,
                                   tsubakit::pstr(fx / "bc" / "in_bc.txt")))
        << "-e /a/b does not also exclude /a/bc | " << result
        << " lines=" << tsubakit::count_results(result.out);
}

TEST_F(general_test, list_round_trips)
{
    const auto &root = test.root();
    const auto fx = root / "lists";
    const auto file_a = tsubakit::write(fx / "a.txt", "hello\n");
    const auto keep = root / "keep.list";
    tsubakit::write(keep, tsubakit::digest(file_a) + " " +
                              tsubakit::pstr(file_a) + "\n");
    auto result = test.sum({"sha256", "-l", keep});
    EXPECT_TRUE(tsubakit::report_matches(result, 0, {{"Processed", "0"}}) &&
                tsubakit::contains(result.out,
                                   "# Kept: " + tsubakit::pstr(file_a)))
        << "<checksum> <path> line only prints # Kept: and stays out of the "
           "counts | "
        << result;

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

    bool adjacent = true;
    std::string why;
    for (int round = 0; round < 40 && adjacent; ++round)
    {
        const auto r = test.sum({"sha256", "-l", adjacent_list, "-t", "8"});
        adjacent = tsubakit::report_matches(r, 0, {{"Hashed", "100"}}) &&
                   count_of(r.out, pair) == 1;
        if (!adjacent)
            why = " round=" + std::to_string(round) +
                  " hashed=" + tsubakit::field(r.out, "Hashed");
    }
    EXPECT_TRUE(adjacent)
        << "the # Kept: comment stays directly above its line while 100 other "
           "files are hashed around it | "
        << why;

    const auto fx_none = root / "none";
    tsubakit::write(fx_none / "one.txt", "a\n");
    tsubakit::write(fx_none / "sub" / "two.txt", "b\n");
    const auto r_none = test.sum({"none", fx_none});
    const auto manifest = root / "none.txt";
    tsubakit::write(manifest, r_none.out);
    const auto r_refeed = test.sum({"sha256", "-l", manifest});
    const auto r_direct = test.sum({"sha256", fx_none});
    EXPECT_TRUE(sorted(tsubakit::result_lines(r_refeed.out)) ==
                    sorted(tsubakit::result_lines(r_direct.out)) &&
                tsubakit::report_matches(r_refeed.out, {{"Hashed", "2"}}))
        << "a <NONE> line is rehashed after being fed back, matching a direct "
           "run | "
        << r_refeed;
}

TEST_F(general_test, error_paths)
{
    const auto &root = test.root();
    const auto fx = root / "error-paths";
    const auto staged = fx / "d";
    tsubakit::write(staged / "f.txt", "x\n");
    const auto dir_list = root / "dir.list";
    tsubakit::write(dir_list, "<NONE> " + tsubakit::pstr(staged) + "\n");

    const auto r_dir = test.sum({"sha256", "-l", dir_list});
    EXPECT_TRUE(tsubakit::report_matches(r_dir, 1, {{"Errors", "1"}}) &&
                tsubakit::count_results(r_dir.out) == 0)
        << "a directory in a list: no output line, Errors 1, exit 1 | "
        << r_dir;

    const auto r_missing =
        test.sum({"sha256", tsubakit::pstr(root) + "/does-not-exist"});
    EXPECT_TRUE(tsubakit::report_matches(
                    r_missing, 1, {{"Errors", "1"}, {"Failed", "0"}}))
        << "a missing path: Errors 1, Failed 0, exit 1 | " << r_missing;

    const auto r_test = test.sum(
        {"sha256", tsubakit::pstr(root) + "/does-not-exist", "--test"});
    EXPECT_TRUE(r_test.rc == 1)
        << "--test reports a scan error with exit 1 | " << r_test;
}

TEST_F(general_test, algorithms_and_streams)
{
    const auto &root = test.root();
    const auto fx = root / "algorithms";
    tsubakit::write(fx / "1.txt", "a\n");
    tsubakit::write(fx / "2.txt", "b\n");
    tsubakit::write(fx / "3.txt", "c\n");
    auto result = test.sum({"none", fx});
    const auto none_lines = lines_starting_with(result.out, "<NONE> ");
    EXPECT_TRUE(tsubakit::report_matches(
                    result, 0, {{"Hashed", "0"}, {"Not hashed", "3"}}) &&
                none_lines.size() == 3)
        << "none: every line is <NONE>, Hashed 0, Not hashed 3 | " << result;

    const auto fx_bad_list = root / "bad-list";
    const auto staged = fx_bad_list / "d";
    tsubakit::write(staged / "f.txt", "x\n");
    result = test.sum({"sha256", "-l", staged});
    EXPECT_TRUE(result.rc != 0)
        << "a list source that fails to read must exit non-zero | " << result;
}

TEST_F(general_test, paths_and_report)
{
    const auto &root = test.root();
    const auto fx = root / "path-forms" / "w";
    tsubakit::write(fx / "#hash.txt", "a\n");
    tsubakit::write(fx / "a b.txt", "b\n");
    tsubakit::write(fx / "a=b.txt", "c\n");
    auto result = test.sum({"sha256", fx});
    EXPECT_TRUE(result.rc == 0 && tsubakit::count_results(result.out) == 3 &&
                tsubakit::contains(result.out, "/#hash.txt") &&
                tsubakit::contains(result.out, "/a b.txt") &&
                tsubakit::contains(result.out, "/a=b.txt"))
        << "paths containing #, a space and = are all handled | " << result;

    const auto fx_report = root / "report" / "d";
    tsubakit::write(fx_report / "f.txt", "x\n");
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
    EXPECT_TRUE(tsubakit::report_matches(result, 0,
                                         {{"Algorithm", "sha256"}}) &&
                stray.empty())
        << "the report block starts with # and carries the right Algorithm | "
        << "unexpected lines: " << (stray.empty() ? "" : stray.front());
}
} // namespace tsubakit::general

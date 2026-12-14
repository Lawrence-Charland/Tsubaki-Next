// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland
// Assisted by DeepSeek.

#include "test_harness.hpp"
#include "test_support.hpp"
#include "test_utilities.hpp"

#include <cctype>
#include <filesystem>
#include <string>

#if !defined(_WIN32)
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace tsubakit::general
{
TEST_F(general_test, compare)
{
    const auto &root = test.root();
    const auto fx = root / "c";
    std::filesystem::create_directories(fx);
    const std::string same(64, 'a');
    const std::string changed(64, 'b');
    const std::string old(64, 'c');
    const std::string moved(64, 'd');
    const std::string fresh(64, 'e');
    const std::string added(64, 'f');
    const auto left = fx / "left.txt";
    const auto right = fx / "right.txt";
    tsubakit::write(left, same + " /p/same\n" + changed + " /p/changed\n" +
                              old + " /p/deleted\n" + moved + " /p/moved\n");
    tsubakit::write(right, same + " /p/same\n" + fresh + " /p/changed\n" +
                               added + " /p/added\n" + moved +
                               " /p/moved-here\n");

    run_options in_fx;
    in_fx.cwd = fx;
    auto result = test.cmp({left, right}, in_fx);
    EXPECT_TRUE(result.rc == 0 &&
                tsubakit::contains(result.out, "[=] /p/same") &&
                tsubakit::contains(result.out, "[!] /p/changed") &&
                !tsubakit::contains(result.out, "[!] /p/same") &&
                !tsubakit::contains(result.out, "[=] /p/changed") &&
                !std::filesystem::exists(fx / "left_to_right.cmp"))
        << "same path: equal checksums are matched, different ones modified, "
           "with the result on stdout and no file written | "
        << result;

    result = test.cmp({left, right, "-o", "-"});
    EXPECT_TRUE(result.rc == 0 &&
                tsubakit::contains(result.out, "[D][1][L]/p/moved\n") &&
                tsubakit::contains(result.out, "[D][1][R]/p/moved-here\n") &&
                tsubakit::contains(result.out, "[U][L]/p/deleted\n") &&
                tsubakit::contains(result.out, "[U][R]/p/added\n") &&
                !tsubakit::contains(result.out, "[D][2]"))
        << "same checksum elsewhere: one group of L and R paths | " << result;

    const auto h_left = fx / "upper-left.txt";
    const auto h_right = fx / "upper-right.txt";
    tsubakit::write(h_left, same + " /u/one\n");
    std::string upper_same = same;
    for (auto &character : upper_same)
        character = static_cast<char>(
            std::toupper(static_cast<unsigned char>(character)));
    tsubakit::write(h_right, upper_same + " /u/one\n");
    result = test.cmp({h_left, h_right, "-o", "-"});
    EXPECT_TRUE(result.rc == 0 &&
                tsubakit::contains(result.out, "[=] /u/one") &&
                !tsubakit::contains(result.out, "[!] /u/one"))
        << "uppercase hexadecimal checksums are not changes | " << result;

    const auto bad = fx / "bad.txt";
    const auto empty = fx / "empty.txt";
    tsubakit::write(bad, "<NONE> /u/none\n/u/bare\n");
    tsubakit::write(empty, "");
    result = test.cmp({bad, empty, "-o", "-"});
    const auto errors_at = result.out.find("[E] Error messages:");
    EXPECT_TRUE(result.rc == 1 && count_of(result.out, "[E] Value:") == 2 &&
                errors_at != std::string::npos &&
                tsubakit::contains(result.out, "[=] Matched:") &&
                !tsubakit::contains(result.out.substr(0, errors_at),
                                    "/u/none"))
        << "an entry without a checksum is an error and is left out | "
        << result;

    const auto dup_left = fx / "dup-left.txt";
    const auto dup_right = fx / "dup-right.txt";
    tsubakit::write(dup_left, same + " /u/same\n" + same + " /u/same\n");
    tsubakit::write(dup_right, same + " /u/same\n");
    result = test.cmp({dup_left, dup_right, "-o", "-"});
    EXPECT_TRUE(result.rc == 0 &&
                count_of(result.out, "[=] /u/same") == 1 &&
                !tsubakit::contains(result.out, "[U][L]/u/same"))
        << "a repeated line is compared once and is not reported twice | "
        << result;

    const auto clash_left = fx / "clash-left.txt";
    const auto clash_right = fx / "clash-right.txt";
    tsubakit::write(clash_left, same + " /u/clash\n" + changed + " /u/clash\n");
    tsubakit::write(clash_right, "");
    result = test.cmp({clash_left, clash_right, "-o", "-"});
    EXPECT_TRUE(result.rc == 64 &&
                tsubakit::contains(result.err, "more than once"))
        << "one path with two checksums on the same side is refused | "
        << result;

    const auto kept = fx / "kept.txt";
    tsubakit::write(kept, same + " /u/kept\n");
    const auto r_left = test.cmp({kept, right, "-o", kept});
    const auto r_right = test.cmp({left, kept, "-o", kept});
    EXPECT_TRUE(r_left.rc == 64 && r_right.rc == 64 &&
                tsubakit::contains(r_left.err, "input files") &&
                read_text(kept) == same + " /u/kept\n")
        << "an output naming either input is refused and leaves it intact | "
        << r_left;
}
} // namespace tsubakit::general

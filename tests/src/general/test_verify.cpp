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

class verify_test : public general_test
{
  protected:
    std::filesystem::path root;
    std::filesystem::path fx;
    std::filesystem::path file_a;
    std::filesystem::path file_b;
    std::filesystem::path manifest;

    void SetUp() override
    {
        root = test.root();
        fx = root / "v";
        file_a = tsubakit::write(fx / "a.txt", "hello\n");
        file_b = tsubakit::write(fx / "b.txt", "world\n");
        manifest = root / "sums.txt";
        test.sum({"sha256", file_a, file_b, "-o", manifest});
    }
};

namespace tsubakit::general
{
TEST_F(verify_test, basics)
{
    auto result = test.verify({manifest, "-o", "-"});
    const auto r_default = test.verify({manifest});
    const auto produced =
        std::filesystem::path(tsubakit::pstr(manifest) + ".verify");
    EXPECT_TRUE(result.rc == 0 &&
                tsubakit::field(result.out, "Changed") == "0" &&
                tsubakit::field(result.out, "Unsure") == "0" &&
                tsubakit::field(result.out, "Errors") == "0" &&
                r_default.rc == 0 &&
                tsubakit::field(r_default.out, "Changed") == "0" &&
                !std::filesystem::exists(produced))
        << "unchanged: Changed/Unsure/Errors all 0, exit 0, and the default "
           "output is stdout | "
        << result;

    tsubakit::write(file_a, "changed\n");
    const auto out = root / "checked.txt";
    result = test.verify({manifest, "-o", out});
    const std::string report =
        std::filesystem::exists(out) ? read_text(out) : "";
    const auto new_digest = tsubakit::digest(file_a);
    const auto r_again = test.verify({out, "-o", "-"});
    EXPECT_TRUE(result.rc == 2 &&
                tsubakit::field(report, "Changed") == "1" &&
                tsubakit::field(report, "Unsure") == "0" &&
                tsubakit::contains(report, "# " + tsubakit::pstr(file_a)) &&
                tsubakit::contains(
                    report, new_digest + "  " + tsubakit::pstr(file_a)) &&
                tsubakit::field(r_again.out, "Changed") == "0" &&
                r_again.rc == 0)
        << "a modified file: Changed 1, exit 2, and the refreshed listing then "
           "verifies as 0 | "
        << result;

    const auto unsure_manifest = root / "unsure.txt";
    tsubakit::write(unsure_manifest, sha256_header + "<NONE> " +
                                         tsubakit::pstr(file_b) + "\n" +
                                         tsubakit::pstr(file_a) + "\n");
    result = test.verify({unsure_manifest, "-o", "-"});
    EXPECT_TRUE(result.rc == 1 &&
                tsubakit::field(result.out, "Changed") == "0" &&
                tsubakit::field(result.out, "Unsure") == "1" &&
                tsubakit::count_results(result.out) == 1 &&
                tsubakit::contains(result.out,
                                   tsubakit::digest(file_b) + "  " +
                                       tsubakit::pstr(file_b)) &&
                tsubakit::contains(
                    result.out, "not a \"<checksum> <path>\" line"))
        << "<NONE> lines count as unsure and still get hashed; a line without "
           "a checksum is an error, which outranks the verify code | "
        << result;

    const auto upper_manifest = root / "upper.txt";
    std::string upper = tsubakit::digest(file_b);
    for (auto &character : upper)
        character = static_cast<char>(
            std::toupper(static_cast<unsigned char>(character)));
    tsubakit::write(upper_manifest, sha256_header + upper + " " +
                                        tsubakit::pstr(file_b) + "\n");
    result = test.verify({upper_manifest, "-o", "-"});
    EXPECT_TRUE(result.rc == 0 &&
                tsubakit::field(result.out, "Changed") == "0")
        << "uppercase hexadecimal checksums are not changes | " << result;

    const std::string before = read_text(manifest);
    result = test.verify({manifest, "-o", manifest});
    EXPECT_TRUE(result.rc == 64 &&
                tsubakit::contains(result.err,
                                   "must not be the input file") &&
                read_text(manifest) == before)
        << "-o naming the input manifest: refused, and the original file is "
           "untouched | "
        << result;

    const auto r_missing = test.verify({root / "no-such-manifest"});
    const auto plain = root / "plain.list";
    tsubakit::write(plain, tsubakit::digest(file_b) + " " +
                               tsubakit::pstr(file_b) + "\n");
    const auto r_plain = test.verify({plain});
    const auto none_manifest = root / "none-manifest.txt";
    test.sum({"none", file_b, "-o", none_manifest});
    const auto r_none = test.verify({none_manifest});
    const auto r_hidden = test.sum({"sha256", file_b, "--verify"});
    EXPECT_TRUE(r_missing.rc == 66 &&
                tsubakit::contains(r_missing.err,
                                   "cannot read the input file") &&
                r_plain.rc == 64 &&
                tsubakit::contains(r_plain.err,
                                   "no \"Algorithm:\" header") &&
                r_none.rc == 64 &&
                tsubakit::contains(r_none.err, "no checksums to verify") &&
                r_hidden.rc == 64)
        << "input errors: missing 66, no Algorithm header 64, none manifest "
           "64, --verify unavailable | "
        << "missing=" << r_missing.rc << " plain=" << r_plain.rc
        << " none=" << r_none.rc << " hidden=" << r_hidden.rc;

    const auto repeated_header = root / "repeated-header.txt";
    tsubakit::write(repeated_header,
                    sha256_header + tsubakit::digest(file_b) + "  " +
                        tsubakit::pstr(file_b) + "\n" + sha256_header +
                        tsubakit::digest(file_a) + "  " +
                        tsubakit::pstr(file_a) + "\n");
    result = test.verify({repeated_header, "-o", "-"});
    EXPECT_TRUE(result.rc == 0 &&
                tsubakit::field(result.out, "Changed") == "0" &&
                tsubakit::count_results(result.out) == 2)
        << "repeated identical Algorithm headers: accepted, both listings "
           "verified | "
        << result;

    const auto conflicted_header = root / "conflicted-header.txt";
    tsubakit::write(conflicted_header,
                    sha256_header + tsubakit::digest(file_b) + "  " +
                        tsubakit::pstr(file_b) + "\n" +
                        "# Algorithm:         md5\n");
    result = test.verify({conflicted_header});
    EXPECT_TRUE(result.rc == 64 &&
                tsubakit::contains(result.err,
                                   "conflicted \"Algorithm:\" headers") &&
                tsubakit::count_results(result.out) == 0)
        << "conflicting Algorithm headers: exit 64 and nothing verified | "
        << result;

    const auto fx_paths = root / "verify-paths";
    tsubakit::write(fx_paths / "#hash.txt", "a\n");
    tsubakit::write(fx_paths / "a b.txt", "b\n");
    tsubakit::write(fx_paths / "a=b.txt", "c\n");
    const auto verify_paths_manifest = root / "verify-paths.txt";
    test.sum({"sha256", fx_paths, "-o", verify_paths_manifest});
    result = test.verify({verify_paths_manifest, "-o", "-"});
    EXPECT_TRUE(result.rc == 0 &&
                tsubakit::field(result.out, "Changed") == "0" &&
                tsubakit::field(result.out, "Unsure") == "0" &&
                tsubakit::count_results(result.out) == 3)
        << "paths containing #, a space and = can be verified | " << result;
}

TEST_F(verify_test, keyed)
{
#if defined(TSUBAKI_NOMAC)
    GTEST_SKIP() << no_mac_reason;
#else
    const auto keyed = root / "keyed.txt";
    test.sum({"hmac_sha256", file_b, "-k", "secret", "-o", keyed});
    const auto r_good = test.verify({keyed, "-k", "secret", "-o", "-"});
    const auto r_bad = test.verify({keyed, "-k", "wrong", "-o", "-"});
    const auto r_nokey = test.verify({keyed, "-o", "-"});
    EXPECT_TRUE(r_good.rc == 0 &&
                tsubakit::field(r_good.out, "Changed") == "0" &&
                r_bad.rc == 2 &&
                tsubakit::field(r_bad.out, "Changed") == "1" &&
                r_nokey.rc == 64 &&
                tsubakit::contains(r_nokey.err, "needs a key"))
        << "keyed algorithms: right key Changed 0, wrong key Changed 1, no "
           "key exit 64 | "
        << r_good << " | " << r_bad;
#endif
}

TEST_F(verify_test, unreadable_path)
{
    if (is_windows)
        GTEST_SKIP() << skip_reason("mode bits or /proc/self/mem");
#if !defined(_WIN32)
    const auto fx_unreadable = root / "unreadable";
    const auto locked =
        tsubakit::write(fx_unreadable / "locked.txt", "secret\n");
    std::filesystem::permissions(locked, std::filesystem::perms::none);
    auto target = locked;
    if (::access(locked.c_str(), R_OK) == 0) // root ignores the mode bits
        target = "/proc/self/mem";
    const auto unreadable_manifest = root / "unreadable.txt";
    tsubakit::write(unreadable_manifest,
                    sha256_header + repeat("0", 64) + " " +
                        tsubakit::pstr(target) + "\n");
    const auto result = test.verify({unreadable_manifest, "-o", "-"});
    std::filesystem::permissions(
        locked, std::filesystem::perms::owner_read |
                    std::filesystem::perms::owner_write |
                    std::filesystem::perms::group_read |
                    std::filesystem::perms::others_read);
    EXPECT_TRUE(result.rc == 1 &&
                tsubakit::field(result.out, "Failed") == "1" &&
                tsubakit::field(result.out, "Unsure") == "1" &&
                tsubakit::contains(
                    result.out, "<NONE>  " + tsubakit::pstr(target)) &&
                tsubakit::contains(
                    result.out, "# Unsure files:\n# " +
                                    tsubakit::pstr(target) + "\n"))
        << "a path that cannot be hashed: Failed 1, unsure 1, exit 1 rather "
           "than 2, and <NONE> in the refreshed listing | "
        << result;
#endif
}
} // namespace tsubakit::general

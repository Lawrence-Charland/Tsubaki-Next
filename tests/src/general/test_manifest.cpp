// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland
// Assisted by DeepSeek.

#include "test_harness.hpp"
#include "test_support.hpp"
#include "test_utilities.hpp"

#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#if !defined(_WIN32)
#include <sys/stat.h>
#include <unistd.h>
#endif

class manifest_test : public general_test
{
  protected:
    std::filesystem::path fx;
    std::filesystem::path target;
    std::filesystem::path marked;
    std::filesystem::path plain;
    std::string text_digest;

    void SetUp() override
    {
        const auto &root = test.root();
        fx = root / "m";
        std::filesystem::create_directories(fx);
        target = fx / "a.txt";
        tsubakit::write(target, "hello\n");
        text_digest = tsubakit::digest_bytes("hello\n");
        marked = fx / "marked.txt";
        plain = fx / "plain.txt";
        tsubakit::write(marked, "# Algorithm: sha256\n" + text_digest + " *" +
                                    tsubakit::pstr(target) + "\n");
        tsubakit::write(plain, "# Algorithm: sha256\n" + text_digest + "  " +
                                   tsubakit::pstr(target) + "\n");
    }
};

namespace tsubakit::general
{
TEST_F(manifest_test, line_format)
{
    auto result = test.verify({marked, "-o", "-"});
    EXPECT_TRUE(result.rc == 0 &&
                tsubakit::field(result.out, "Changed") == "0" &&
                tsubakit::field(result.out, "Failed") == "0" &&
                tsubakit::contains(result.out, text_digest + "  " +
                                                     tsubakit::pstr(target) +
                                                     "\n"))
        << "the binary marker of sha256sum --binary is not part of the path | "
        << result;

    result = test.cmp({marked, plain, "-o", "-"});
    EXPECT_TRUE(result.rc == 0 &&
                tsubakit::contains(result.out,
                                   "[=] " + tsubakit::pstr(target) + "\n"))
        << "a marked line and a two-space line name the same file | "
        << result;

    const auto manifest = fx / "sep.txt";
    test.sum({"sha256", target, "-o", manifest});
    const std::string line = text_digest + "  " + tsubakit::pstr(target);
    const auto r_refeed = test.sum({"sha256", "-l", manifest, "-f", "-o", "-"});
    EXPECT_TRUE(tsubakit::contains(read_text(manifest), line) &&
                r_refeed.rc == 0 &&
                tsubakit::result_lines(r_refeed.out) ==
                    std::vector<std::string>{line})
        << "sum writes two spaces after the checksum, and the line reads back "
           "unchanged | "
        << r_refeed;

    const std::vector<std::pair<std::string, std::string>> forms{
        {"one", text_digest + " " + tsubakit::pstr(target)},
        {"two", text_digest + "  " + tsubakit::pstr(target)},
        {"tab", text_digest + "\t" + tsubakit::pstr(target)},
        {"tab-space", text_digest + "\t " + tsubakit::pstr(target)},
        {"marker", text_digest + " *" + tsubakit::pstr(target)},
    };
    std::string broken;
    for (const auto &[label, text] : forms)
    {
        const auto spaced = fx / ("space-" + label + ".txt");
        tsubakit::write(spaced, "# Algorithm: sha256\n" + text + "\n");
        const auto r = test.verify({spaced, "-o", "-"});
        if (!(r.rc == 0 && tsubakit::field(r.out, "Failed") == "0" &&
              tsubakit::field(r.out, "Changed") == "0"))
            broken += (broken.empty() ? "" : "; ") + label + ": rc=" +
                      std::to_string(r.rc) + " err=" + r.err;
    }
    EXPECT_TRUE(broken.empty())
        << "one space, two spaces and a tab separate the fields; one space "
           "before * is still the binary marker | "
        << broken;

    const auto bad_escape = fx / "bad-escape.txt";
    tsubakit::write(bad_escape,
                    "# Algorithm: sha256\n\\" + text_digest + "  a\\q.txt\n");
    const auto r_bad = test.verify({bad_escape, "-o", "-"});
    EXPECT_TRUE(r_bad.rc == 1 && tsubakit::field(r_bad.out, "Errors") == "1")
        << "an escape sequence coreutils does not define makes the line "
           "invalid | "
        << r_bad;

    const auto recorded = fx / "record.txt";
    const auto r_record =
        test.sum({"sha256", target, "-r     arg", "-o", recorded});
    const std::string recorded_text = read_text(recorded);
    bool one_line = false;
    for (const auto &line : split_lines(recorded_text))
        if (tsubakit::starts_with(line, "# Argument:"))
            one_line = tsubakit::ends_with(line, " arg");
    EXPECT_TRUE(r_record.rc == 1 &&
                tsubakit::field(recorded_text, "Errors") == "1" &&
                count_of(recorded_text, "# Argument:") == 1 && one_line)
        << "an -r value with spaces stays one # Argument: line | "
        << recorded_text << " err=" << r_record.err;
}

TEST_F(manifest_test, star_path)
{
    if (is_windows)
        GTEST_SKIP() << skip_reason("a file name containing *");
    const auto star = fx / "*star";
    const auto star_manifest = fx / "star.txt";
    const std::string want_star = tsubakit::digest_bytes("x\n") + "  *star";
    tsubakit::write(star, "x\n");
    run_options in_fx;
    in_fx.cwd = fx;
    const auto r_star =
        test.sum({"sha256", "*star", "-o", star_manifest}, in_fx);
    const auto r_star_refeed =
        test.sum({"sha256", "-l", star_manifest, "-f", "-o", "-"}, in_fx);
    EXPECT_TRUE(tsubakit::result_lines(read_text(star_manifest)) ==
                    std::vector<std::string>{want_star} &&
                r_star_refeed.rc == 0 &&
                tsubakit::result_lines(r_star_refeed.out) ==
                    std::vector<std::string>{want_star})
        << "a path that starts with * keeps its star, because the two-space "
           "separation is unambiguous | "
        << r_star_refeed;
}

TEST_F(manifest_test, escaped_names)
{
    if (is_windows)
        GTEST_SKIP() << skip_reason("a backslash or a newline in a file name");
    const auto odd = fx / "odd";
    const auto odd_manifest = fx / "odd.txt";
    std::filesystem::create_directories(odd);
    tsubakit::write(odd / "back\\slash.txt", "b\n");
    tsubakit::write(odd / "new\nline.txt", "n\n");
    run_options in_odd;
    in_odd.cwd = odd;
    const auto r_odd = test.sum(
        {"sha256", "back\\slash.txt", "new\nline.txt", "-o", odd_manifest},
        in_odd);
    const auto r_odd_refeed =
        test.sum({"sha256", "-l", odd_manifest, "-f", "-o", "-"}, in_odd);
    const auto want_odd =
        sorted({std::string("\\") + tsubakit::digest_bytes("b\n") +
                    "  back\\\\slash.txt",
                std::string("\\") + tsubakit::digest_bytes("n\n") +
                    "  new\\nline.txt"});
    const auto got_odd = sorted(body_lines(read_text(odd_manifest)));
    const auto got_refeed = sorted(body_lines(r_odd_refeed.out));
    EXPECT_TRUE(r_odd.rc == 0 && got_odd == want_odd &&
                r_odd_refeed.rc == 0 && got_refeed == want_odd &&
                tsubakit::field(r_odd_refeed.out, "Failed") == "0")
        << "a name coreutils would escape is written escaped, and reads back "
           "unchanged | "
        << tsubakit::join(got_odd, " | ") << " / "
        << tsubakit::join(got_refeed, " | ");

    tsubakit::write(odd / "new\nline.txt", "n2\n");
    const auto r_report = test.verify({odd_manifest, "-o", "-"}, in_odd);
    const bool name_ok = tsubakit::contains(
        r_report.out, "# Changed files:\n# new\\nline.txt\n");
    const bool stray = tsubakit::contains(r_report.out, "\nline.txt\n");
    EXPECT_TRUE(r_report.rc == 2 && name_ok && !stray)
        << "a changed name with a newline stays on one comment line in the "
           "verify report | "
        << r_report;
}

TEST_F(manifest_test, whitespace_names)
{
    if (is_windows)
        GTEST_SKIP() << skip_reason("trailing spaces or a carriage return in "
                                    "a file name");
    const auto spaced_dir = fx / "spaced";
    const auto spaced_manifest = fx / "spaced.txt";
    std::filesystem::create_directories(spaced_dir);
    tsubakit::write(spaced_dir / " lead.txt", "l\n");
    tsubakit::write(spaced_dir / "trail.txt ", "t\n");
    tsubakit::write(spaced_dir / "car\rret", "c\n");
    run_options in_spaced;
    in_spaced.cwd = spaced_dir;
    const auto r_spaced = test.sum({"sha256", " lead.txt", "trail.txt ",
                                    "car\rret", "-o", spaced_manifest},
                                   in_spaced);
    const auto want_spaced =
        sorted({tsubakit::digest_bytes("l\n") + "   lead.txt",
                tsubakit::digest_bytes("t\n") + "  trail.txt ",
                std::string("\\") + tsubakit::digest_bytes("c\n") +
                    "  car\\rret"});
    const auto got_spaced = sorted(body_lines(read_text(spaced_manifest)));
    const auto r_spaced_refeed = test.sum(
        {"sha256", "-l", spaced_manifest, "-f", "-o", "-"}, in_spaced);
    const auto got_spaced_refeed = sorted(body_lines(r_spaced_refeed.out));
    const auto r_spaced_verify =
        test.verify({spaced_manifest, "-o", "-"}, in_spaced);
    EXPECT_TRUE(r_spaced.rc == 0 && got_spaced == want_spaced &&
                r_spaced_refeed.rc == 0 &&
                got_spaced_refeed == want_spaced &&
                r_spaced_verify.rc == 0 &&
                tsubakit::field(r_spaced_verify.out, "Failed") == "0" &&
                tsubakit::field(r_spaced_verify.out, "Changed") == "0")
        << "leading and trailing spaces in a name are part of the path, and a "
           "carriage return is escaped | "
        << r_spaced_verify;

    const auto lead_three = fx / "lead-three.txt";
    tsubakit::write(lead_three, "# Algorithm: sha256\n" +
                                    tsubakit::digest_bytes("l\n") +
                                    "   lead.txt\n");
    tsubakit::write(fx / "*", "x\n");
    const auto star_only = fx / "star-only.txt";
    tsubakit::write(star_only, "# Algorithm: sha256\n" +
                                   tsubakit::digest_bytes("x\n") + " *\n");
    const auto r_lead = test.verify({lead_three, "-o", "-"}, in_spaced);
    run_options in_fx2;
    in_fx2.cwd = fx;
    const auto r_star_only = test.verify({star_only, "-o", "-"}, in_fx2);
    EXPECT_TRUE(r_lead.rc == 0 &&
                tsubakit::field(r_lead.out, "Hashed") == "1" &&
                tsubakit::field(r_lead.out, "Failed") == "0" &&
                r_star_only.rc == 0 &&
                tsubakit::field(r_star_only.out, "Hashed") == "1" &&
                tsubakit::field(r_star_only.out, "Failed") == "0")
        << "an extra space stays in the name, and a lone * after one space is "
           "a name | "
        << r_lead << " | " << r_star_only;
}
} // namespace tsubakit::general

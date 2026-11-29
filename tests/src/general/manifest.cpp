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
// ---------------------------------------------------------------- 38-39, 53-60

void test_manifest_lines(tests::Harness &h,
                         const std::filesystem::path &root)
{
    tests::section("38-39, 53-60 Manifest line format");
    const auto fx = root / "m";
    std::filesystem::create_directories(fx);
    const auto target = fx / "a.txt";
    tests::write(target, "hello\n");
    const auto text_digest = tests::digest_bytes("hello\n");
    const auto marked = fx / "marked.txt";
    const auto plain = fx / "plain.txt";
    tests::write(marked, "# Algorithm: sha256\n" + text_digest + " *" +
                             tests::pstr(target) + "\n");
    tests::write(plain, "# Algorithm: sha256\n" + text_digest + "  " +
                            tests::pstr(target) + "\n");

    std::string name =
        "the binary marker of sha256sum --binary is not part of the path";
    auto r = h.verify({tests::pstr(marked), "-o", "-"});
    h.check("38", name,
            r.rc == 0 && tests::field(r.out, "Changed") == "0" &&
                tests::field(r.out, "Failed") == "0" &&
                tests::contains(r.out,
                                text_digest + "  " + tests::pstr(target) + "\n"),
            "rc=" + std::to_string(r.rc) + " out=" + r.out + " err=" + r.err);

    name = "a marked line and a two-space line name the same file";
    r = h.cmp({tests::pstr(marked), tests::pstr(plain), "-o", "-"});
    h.check("39", name,
            r.rc == 0 &&
                tests::contains(r.out, "[=] " + tests::pstr(target) + "\n"),
            "rc=" + std::to_string(r.rc) + " out=" + r.out);

    name = "sum writes two spaces after the checksum, and the line reads back "
           "unchanged";
    const auto manifest = fx / "sep.txt";
    h.sum({"sha256", tests::pstr(target), "-o", tests::pstr(manifest)});
    const std::string line = text_digest + "  " + tests::pstr(target);
    const auto r_refeed = h.sum(
        {"sha256", "-l", tests::pstr(manifest), "-f", "-o", "-"});
    h.check("53", name,
            tests::contains(read_text(manifest), line) && r_refeed.rc == 0 &&
                tests::result_lines(r_refeed.out) ==
                    std::vector<std::string>{line},
            "manifest=" + read_text(manifest) + " refeed=" + r_refeed.out);

    name = "a path that starts with * keeps its star, because the two-space "
           "separation is unambiguous";
    const auto star = fx / "*star";
    const auto star_manifest = fx / "star.txt";
    const std::string want_star = tests::digest_bytes("x\n") + "  *star";
    if (is_windows)
        h.skip("54", name, skip_reason("a file name containing *"));
    else
    {
        tests::write(star, "x\n");
        Options in_fx;
        in_fx.cwd = fx;
        const auto r_star =
            h.sum({"sha256", "*star", "-o", tests::pstr(star_manifest)}, in_fx);
        const auto r_star_refeed =
            h.sum({"sha256", "-l", tests::pstr(star_manifest), "-f", "-o", "-"},
                  in_fx);
        h.check("54", name,
                tests::result_lines(read_text(star_manifest)) ==
                        std::vector<std::string>{want_star} &&
                    r_star_refeed.rc == 0 &&
                    tests::result_lines(r_star_refeed.out) ==
                        std::vector<std::string>{want_star},
                "manifest=" + read_text(star_manifest) + " refeed=" +
                    r_star_refeed.out);
    }

    const auto odd = fx / "odd";
    const auto odd_manifest = fx / "odd.txt";
    name = "a name coreutils would escape is written escaped, and reads back "
           "unchanged";
    if (is_windows)
        h.skip("55", name, skip_reason("a backslash or a newline in a file name"));
    else
    {
        std::filesystem::create_directories(odd);
        tests::write(odd / "back\\slash.txt", "b\n");
        tests::write(odd / "new\nline.txt", "n\n");
        Options in_odd;
        in_odd.cwd = odd;
        const auto r_odd =
            h.sum({"sha256", "back\\slash.txt", "new\nline.txt", "-o",
                   tests::pstr(odd_manifest)},
                  in_odd);
        const auto r_odd_refeed =
            h.sum({"sha256", "-l", tests::pstr(odd_manifest), "-f", "-o", "-"},
                  in_odd);
        const auto want_odd = sorted(
            {std::string("\\") + tests::digest_bytes("b\n") + "  back\\\\slash.txt",
             std::string("\\") + tests::digest_bytes("n\n") + "  new\\nline.txt"});
        const auto got_odd = sorted(body_lines(read_text(odd_manifest)));
        const auto got_refeed = sorted(body_lines(r_odd_refeed.out));
        h.check("55", name,
                r_odd.rc == 0 && got_odd == want_odd && r_odd_refeed.rc == 0 &&
                    got_refeed == want_odd &&
                    tests::field(r_odd_refeed.out, "Failed") == "0",
                "manifest=" + tests::join(got_odd, " | ") + " refeed=" +
                    tests::join(got_refeed, " | ") + " rc=" +
                    std::to_string(r_odd.rc) + " err=" + r_odd.err);
    }

    name = "one space, two spaces and a tab separate the fields; one space "
           "before * is still the binary marker";
    const std::vector<std::pair<std::string, std::string>> forms{
        {"one", text_digest + " " + tests::pstr(target)},
        {"two", text_digest + "  " + tests::pstr(target)},
        {"tab", text_digest + "\t" + tests::pstr(target)},
        {"tab-space", text_digest + "\t " + tests::pstr(target)},
        {"marker", text_digest + " *" + tests::pstr(target)},
    };
    std::string broken;
    for (const auto &[label, text] : forms)
    {
        const auto spaced = fx / ("space-" + label + ".txt");
        tests::write(spaced, "# Algorithm: sha256\n" + text + "\n");
        const auto result = h.verify({tests::pstr(spaced), "-o", "-"});
        if (!(result.rc == 0 && tests::field(result.out, "Failed") == "0" &&
              tests::field(result.out, "Changed") == "0"))
            broken += (broken.empty() ? "" : "; ") + label + ": rc=" +
                      std::to_string(result.rc) + " err=" + result.err;
    }
    h.check("56", name, broken.empty(), broken);

    const auto spaced_dir = fx / "spaced";
    const auto spaced_manifest = fx / "spaced.txt";
    name = "leading and trailing spaces in a name are part of the path, and a "
           "carriage return is escaped";
    if (is_windows)
        h.skip("58", name,
               skip_reason("trailing spaces or a carriage return in a file "
                           "name"));
    else
    {
        std::filesystem::create_directories(spaced_dir);
        tests::write(spaced_dir / " lead.txt", "l\n");
        tests::write(spaced_dir / "trail.txt ", "t\n");
        tests::write(spaced_dir / "car\rret", "c\n");
        Options in_spaced;
        in_spaced.cwd = spaced_dir;
        const auto r_spaced =
            h.sum({"sha256", " lead.txt", "trail.txt ", "car\rret", "-o",
                   tests::pstr(spaced_manifest)},
                  in_spaced);
        const auto want_spaced = sorted(
            {tests::digest_bytes("l\n") + "   lead.txt",
             tests::digest_bytes("t\n") + "  trail.txt ",
             std::string("\\") + tests::digest_bytes("c\n") + "  car\\rret"});
        const auto got_spaced = sorted(body_lines(read_text(spaced_manifest)));
        const auto r_spaced_refeed =
            h.sum({"sha256", "-l", tests::pstr(spaced_manifest), "-f", "-o",
                   "-"},
                  in_spaced);
        const auto got_spaced_refeed =
            sorted(body_lines(r_spaced_refeed.out));
        const auto r_spaced_verify =
            h.verify({tests::pstr(spaced_manifest), "-o", "-"}, in_spaced);
        h.check("58", name,
                r_spaced.rc == 0 && got_spaced == want_spaced &&
                    r_spaced_refeed.rc == 0 &&
                    got_spaced_refeed == want_spaced &&
                    r_spaced_verify.rc == 0 &&
                    tests::field(r_spaced_verify.out, "Failed") == "0" &&
                    tests::field(r_spaced_verify.out, "Changed") == "0",
                "manifest=" + tests::join(got_spaced, " | ") + " refeed=" +
                    tests::join(got_spaced_refeed, " | ") + " verify=" +
                    r_spaced_verify.out);
    }

    name = "an extra space stays in the name, and a lone * after one space is "
           "a name";
    if (is_windows)
        h.skip("59", name,
               skip_reason("a file name that only differs by a leading "
                           "space"));
    else
    {
        const auto lead_three = fx / "lead-three.txt";
        tests::write(lead_three, "# Algorithm: sha256\n" +
                                     tests::digest_bytes("l\n") +
                                     "   lead.txt\n");
        tests::write(fx / "*", "x\n");
        const auto star_only = fx / "star-only.txt";
        tests::write(star_only, "# Algorithm: sha256\n" +
                                    tests::digest_bytes("x\n") + " *\n");
        Options in_spaced;
        in_spaced.cwd = spaced_dir;
        const auto r_lead =
            h.verify({tests::pstr(lead_three), "-o", "-"}, in_spaced);
        Options in_fx2;
        in_fx2.cwd = fx;
        const auto r_star_only =
            h.verify({tests::pstr(star_only), "-o", "-"}, in_fx2);
        h.check("59", name,
                r_lead.rc == 0 && tests::field(r_lead.out, "Hashed") == "1" &&
                    tests::field(r_lead.out, "Failed") == "0" &&
                    r_star_only.rc == 0 &&
                    tests::field(r_star_only.out, "Hashed") == "1" &&
                    tests::field(r_star_only.out, "Failed") == "0",
                "lead=" + r_lead.out + " star=" + r_star_only.out);
    }

    name = "an escape sequence coreutils does not define makes the line "
           "invalid";
    const auto bad_escape = fx / "bad-escape.txt";
    tests::write(bad_escape,
                 "# Algorithm: sha256\n\\" + text_digest + "  a\\q.txt\n");
    const auto r_bad = h.verify({tests::pstr(bad_escape), "-o", "-"});
    h.check("60", name,
            r_bad.rc == 1 && tests::field(r_bad.out, "Errors") == "1",
            "rc=" + std::to_string(r_bad.rc) + " out=" + r_bad.out);

    name = "a changed name with a newline stays on one comment line in the "
           "verify report";
    if (is_windows)
        h.skip("57", name, skip_reason("a newline in a file name"));
    else
    {
        tests::write(odd / "new\nline.txt", "n2\n");
        Options in_odd;
        in_odd.cwd = odd;
        const auto r_report =
            h.verify({tests::pstr(odd_manifest), "-o", "-"}, in_odd);
        const bool name_ok =
            tests::contains(r_report.out, "# Changed files:\n# new\\nline.txt\n");
        const bool stray = tests::contains(r_report.out, "\nline.txt\n");
        h.check("57", name,
                r_report.rc == 0 && name_ok && !stray,
                "rc=" + std::to_string(r_report.rc) + " stray=" +
                    (stray ? "yes" : "no") + " report=" + r_report.out);
    }
}
} // namespace tests::general

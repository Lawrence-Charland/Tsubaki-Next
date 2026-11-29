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
// ---------------------------------------------------------------- 22-30

void test_verify(tests::Harness &h, const std::filesystem::path &root)
{
    tests::section("22-30 Verify");
    const auto fx = root / "v";
    auto a = tests::write(fx / "a.txt", "hello\n");
    const auto b = tests::write(fx / "b.txt", "world\n");
    const auto manifest = root / "sums.txt";
    h.sum({"sha256", tests::pstr(a), tests::pstr(b), "-o",
           tests::pstr(manifest)});

    std::string name = "unchanged: Changed/Unsure/Errors all 0, exit 0, and "
                       "the default output is stdout";
    auto r = h.verify({tests::pstr(manifest), "-o", "-"});
    const auto r_default = h.verify({tests::pstr(manifest)});
    const auto produced = std::filesystem::path(tests::pstr(manifest) + ".verify");
    h.check("22", name,
            r.rc == 0 && tests::field(r.out, "Changed") == "0" &&
                tests::field(r.out, "Unsure") == "0" &&
                tests::field(r.out, "Errors") == "0" && r_default.rc == 0 &&
                tests::field(r_default.out, "Changed") == "0" &&
                !std::filesystem::exists(produced),
            "rc=" + std::to_string(r.rc) +
                " changed=" + tests::field(r.out, "Changed") +
                " default_changed=" + tests::field(r_default.out, "Changed") +
                " default_created=" +
                (std::filesystem::exists(produced) ? "yes" : "no"));

    name = "a modified file: Changed 1, exit still 0, the output holds the new "
           "checksums";
    tests::write(a, "changed\n");
    const auto out = root / "checked.txt";
    r = h.verify({tests::pstr(manifest), "-o", tests::pstr(out)});
    const std::string report =
        std::filesystem::exists(out) ? read_text(out) : "";
    const auto new_digest = tests::digest(a);
    const auto r_again = h.verify({tests::pstr(out), "-o", "-"});
    h.check("23", name,
            r.rc == 0 && tests::field(report, "Changed") == "1" &&
                tests::field(report, "Unsure") == "0" &&
                tests::contains(report, "# " + tests::pstr(a)) &&
                tests::contains(report, new_digest + "  " + tests::pstr(a)) &&
                tests::field(r_again.out, "Changed") == "0",
            "rc=" + std::to_string(r.rc) +
                " changed=" + tests::field(report, "Changed") +
                " on_second_run=" + tests::field(r_again.out, "Changed"));

    name = "<NONE> lines count as unsure and still get hashed; a line without "
           "a checksum is an error";
    const auto unsure_manifest = root / "unsure.txt";
    tests::write(unsure_manifest, sha256_header + "<NONE> " + tests::pstr(b) +
                                      "\n" + tests::pstr(a) + "\n");
    r = h.verify({tests::pstr(unsure_manifest), "-o", "-"});
    h.check("24", name,
            r.rc == 1 && tests::field(r.out, "Changed") == "0" &&
                tests::field(r.out, "Unsure") == "1" &&
                tests::count_results(r.out) == 1 &&
                tests::contains(r.out,
                                tests::digest(b) + "  " + tests::pstr(b)) &&
                tests::contains(r.out, "not a \"<checksum> <path>\" line"),
            "rc=" + std::to_string(r.rc) +
                " unsure=" + tests::field(r.out, "Unsure") +
                " lines=" + std::to_string(tests::count_results(r.out)));

    name = "uppercase hexadecimal checksums are not changes";
    const auto upper_manifest = root / "upper.txt";
    std::string upper = tests::digest(b);
    for (auto &c : upper)
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    tests::write(upper_manifest,
                 sha256_header + upper + " " + tests::pstr(b) + "\n");
    r = h.verify({tests::pstr(upper_manifest), "-o", "-"});
    h.check("25", name,
            r.rc == 0 && tests::field(r.out, "Changed") == "0",
            "rc=" + std::to_string(r.rc) +
                " changed=" + tests::field(r.out, "Changed"));

    name = "-o naming the input manifest: refused, and the original file is "
           "untouched";
    const std::string before = read_text(manifest);
    r = h.verify({tests::pstr(manifest), "-o", tests::pstr(manifest)});
    h.check("26", name,
            r.rc == 64 && tests::contains(r.err, "must not be the input file") &&
                read_text(manifest) == before,
            "rc=" + std::to_string(r.rc) + " input_changed=" +
                (read_text(manifest) != before ? "yes" : "no"));

    name = "input errors: missing 66, no Algorithm header 64, none manifest "
           "64, --verify unavailable";
    const auto r_missing = h.verify({tests::pstr(root / "no-such-manifest")});
    const auto plain = root / "plain.list";
    tests::write(plain, tests::digest(b) + " " + tests::pstr(b) + "\n");
    const auto r_plain = h.verify({tests::pstr(plain)});
    const auto none_manifest = root / "none-manifest.txt";
    h.sum({"none", tests::pstr(b), "-o", tests::pstr(none_manifest)});
    const auto r_none = h.verify({tests::pstr(none_manifest)});
    const auto r_hidden = h.sum({"sha256", tests::pstr(b), "--verify"});
    h.check("27", name,
            r_missing.rc == 66 &&
                tests::contains(r_missing.err, "cannot read the input file") &&
                r_plain.rc == 64 &&
                tests::contains(r_plain.err, "no \"Algorithm:\" header") &&
                r_none.rc == 64 &&
                tests::contains(r_none.err, "no checksums to verify") &&
                r_hidden.rc == 64,
            "rc: missing=" + std::to_string(r_missing.rc) + " plain=" +
                std::to_string(r_plain.rc) + " none=" +
                std::to_string(r_none.rc) + " hidden=" +
                std::to_string(r_hidden.rc));

    name = "keyed algorithms: right key Changed 0, wrong key Changed 1, no key "
           "exit 64";
    const auto keyed = root / "keyed.txt";
    h.sum({"hmac_sha256", tests::pstr(b), "-k", "secret", "-o",
           tests::pstr(keyed)});
    const auto r_good =
        h.verify({tests::pstr(keyed), "-k", "secret", "-o", "-"});
    const auto r_bad = h.verify({tests::pstr(keyed), "-k", "wrong", "-o", "-"});
    const auto r_nokey = h.verify({tests::pstr(keyed), "-o", "-"});
    h.check("28", name,
            r_good.rc == 0 && tests::field(r_good.out, "Changed") == "0" &&
                r_bad.rc == 0 && tests::field(r_bad.out, "Changed") == "1" &&
                r_nokey.rc == 64 && tests::contains(r_nokey.err, "needs a key"),
            "rc: good=" + std::to_string(r_good.rc) +
                " bad=" + std::to_string(r_bad.rc) +
                " nokey=" + std::to_string(r_nokey.rc) +
                " bad_changed=" + tests::field(r_bad.out, "Changed"));

    name = "paths containing #, a space and = can be verified";
    const auto fx29 = root / "v29";
    tests::write(fx29 / "#hash.txt", "a\n");
    tests::write(fx29 / "a b.txt", "b\n");
    tests::write(fx29 / "a=b.txt", "c\n");
    const auto manifest29 = root / "v29.txt";
    h.sum({"sha256", tests::pstr(fx29), "-o", tests::pstr(manifest29)});
    r = h.verify({tests::pstr(manifest29), "-o", "-"});
    h.check("29", name,
            r.rc == 0 && tests::field(r.out, "Changed") == "0" &&
                tests::field(r.out, "Unsure") == "0" &&
                tests::count_results(r.out) == 3,
            "rc=" + std::to_string(r.rc) +
                " changed=" + tests::field(r.out, "Changed") +
                " lines=" + std::to_string(tests::count_results(r.out)));

    name = "a path that cannot be hashed: Failed 1, unsure 1, exit 1, and "
           "<NONE> in the refreshed listing";
    if (is_windows)
    {
        h.skip("30", name, skip_reason("mode bits or /proc/self/mem"));
        return;
    }
#if !defined(_WIN32)
    const auto fx30 = root / "v30";
    const auto locked = tests::write(fx30 / "locked.txt", "secret\n");
    std::filesystem::permissions(locked, std::filesystem::perms::none);
    auto target = locked;
    if (::access(locked.c_str(), R_OK) == 0) // root ignores the mode bits
        target = "/proc/self/mem";
    const auto manifest30 = root / "v30.txt";
    tests::write(manifest30, sha256_header + repeat("0", 64) + " " +
                                 tests::pstr(target) + "\n");
    r = h.verify({tests::pstr(manifest30), "-o", "-"});
    std::filesystem::permissions(
        locked, std::filesystem::perms::owner_read |
                    std::filesystem::perms::owner_write |
                    std::filesystem::perms::group_read |
                    std::filesystem::perms::others_read);
    h.check("30", name,
            r.rc == 1 && tests::field(r.out, "Failed") == "1" &&
                tests::field(r.out, "Unsure") == "1" &&
                tests::contains(r.out, "<NONE>  " + tests::pstr(target)) &&
                tests::contains(r.out, "# Unsure files:\n# " +
                                            tests::pstr(target) + "\n"),
            "rc=" + std::to_string(r.rc) +
                " failed=" + tests::field(r.out, "Failed") +
                " unsure=" + tests::field(r.out, "Unsure"));
#endif
}
} // namespace tests::general

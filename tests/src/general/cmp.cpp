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
// ---------------------------------------------------------------- 31-37

void test_cmp(tests::Harness &h, const std::filesystem::path &root)
{
    tests::section("31-37 Compare");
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
    tests::write(left, same + " /p/same\n" + changed + " /p/changed\n" + old +
                            " /p/deleted\n" + moved + " /p/moved\n");
    tests::write(right, same + " /p/same\n" + fresh + " /p/changed\n" + added +
                             " /p/added\n" + moved + " /p/moved-here\n");

    std::string name = "same path: equal checksums are matched, different ones "
                       "modified, with the result on stdout and no file "
                       "written";
    Options in_fx;
    in_fx.cwd = fx;
    auto r = h.cmp({tests::pstr(left), tests::pstr(right)}, in_fx);
    h.check("31", name,
            r.rc == 0 && tests::contains(r.out, "[=] /p/same") &&
                tests::contains(r.out, "[!] /p/changed") &&
                !tests::contains(r.out, "[!] /p/same") &&
                !tests::contains(r.out, "[=] /p/changed") &&
                !std::filesystem::exists(fx / "left_to_right.cmp"),
            "rc=" + std::to_string(r.rc) + " out=" + r.out);

    name = "same checksum elsewhere: one group of L and R paths";
    r = h.cmp({tests::pstr(left), tests::pstr(right), "-o", "-"});
    h.check("32", name,
            r.rc == 0 && tests::contains(r.out, "[D][1][L]/p/moved\n") &&
                tests::contains(r.out, "[D][1][R]/p/moved-here\n") &&
                tests::contains(r.out, "[U][L]/p/deleted\n") &&
                tests::contains(r.out, "[U][R]/p/added\n") &&
                !tests::contains(r.out, "[D][2]"),
            "rc=" + std::to_string(r.rc) + " out=" + r.out);

    name = "uppercase hexadecimal checksums are not changes";
    const auto h_left = fx / "upper-left.txt";
    const auto h_right = fx / "upper-right.txt";
    tests::write(h_left, same + " /u/one\n");
    std::string upper_same = same;
    for (auto &c : upper_same)
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    tests::write(h_right, upper_same + " /u/one\n");
    r = h.cmp({tests::pstr(h_left), tests::pstr(h_right), "-o", "-"});
    h.check("33", name,
            r.rc == 0 && tests::contains(r.out, "[=] /u/one") &&
                !tests::contains(r.out, "[!] /u/one"),
            "rc=" + std::to_string(r.rc) + " out=" + r.out);

    name = "an entry without a checksum is an error and is left out";
    const auto bad = fx / "bad.txt";
    const auto empty = fx / "empty.txt";
    tests::write(bad, "<NONE> /u/none\n/u/bare\n");
    tests::write(empty, "");
    r = h.cmp({tests::pstr(bad), tests::pstr(empty), "-o", "-"});
    const auto errors_at = r.out.find("[E] Error messages:");
    h.check("34", name,
            r.rc == 1 && count_of(r.out, "[E] Value:") == 2 &&
                errors_at != std::string::npos &&
                tests::contains(r.out, "[=] Matched:") &&
                !tests::contains(r.out.substr(0, errors_at), "/u/none"),
            "rc=" + std::to_string(r.rc) + " out=" + r.out);

    name = "a repeated line is compared once and is not reported twice";
    const auto dup_left = fx / "dup-left.txt";
    const auto dup_right = fx / "dup-right.txt";
    tests::write(dup_left, same + " /u/same\n" + same + " /u/same\n");
    tests::write(dup_right, same + " /u/same\n");
    r = h.cmp({tests::pstr(dup_left), tests::pstr(dup_right), "-o", "-"});
    h.check("35", name,
            r.rc == 0 && count_of(r.out, "[=] /u/same") == 1 &&
                !tests::contains(r.out, "[U][L]/u/same"),
            "rc=" + std::to_string(r.rc) + " out=" + r.out);

    name = "one path with two checksums on the same side is refused";
    const auto clash_left = fx / "clash-left.txt";
    const auto clash_right = fx / "clash-right.txt";
    tests::write(clash_left, same + " /u/clash\n" + changed + " /u/clash\n");
    tests::write(clash_right, "");
    r = h.cmp({tests::pstr(clash_left), tests::pstr(clash_right), "-o", "-"});
    h.check("36", name,
            r.rc == 64 && tests::contains(r.err, "more than once"),
            "rc=" + std::to_string(r.rc) + " err=" + r.err);

    name = "an output naming either input is refused and leaves it intact";
    const auto kept = fx / "kept.txt";
    tests::write(kept, same + " /u/kept\n");
    const auto r_left =
        h.cmp({tests::pstr(kept), tests::pstr(right), "-o", tests::pstr(kept)});
    const auto r_right =
        h.cmp({tests::pstr(left), tests::pstr(kept), "-o", tests::pstr(kept)});
    h.check("37", name,
            r_left.rc == 64 && r_right.rc == 64 &&
                tests::contains(r_left.err, "input files") &&
                read_text(kept) == same + " /u/kept\n",
            "rc=" + std::to_string(r_left.rc) + "/" +
                std::to_string(r_right.rc) + " text=" + read_text(kept));
}
} // namespace tests::general

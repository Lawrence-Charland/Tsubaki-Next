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
#include <set>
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
// ---------------------------------------------------------------- 61-64

void test_completion(tests::Harness &h, const std::filesystem::path &root)
{
    tests::section("61-64 Completion");
    std::string name = "-C needs no subcommand, wins over argument errors, "
                       "and every --option in --help is in its list";
    const auto r = h.run({"-C"});
    const auto r_junk = h.run({"-C", "junk"});
    const auto r_help = h.run({"--help"});
    const auto words = tests::split_ws(r.out);
    std::set<std::string> word_set(words.begin(), words.end());
    std::set<std::string> advertised;
    for (std::size_t i = 0; i + 1 < r_help.out.size(); ++i)
    {
        if (r_help.out[i] != '-' || r_help.out[i + 1] != '-')
            continue;
        if (i != 0 && (std::isalnum(static_cast<unsigned char>(r_help.out[i - 1])) ||
                       r_help.out[i - 1] == '-'))
            continue;
        std::size_t end = i + 2;
        if (end >= r_help.out.size() ||
            !std::islower(static_cast<unsigned char>(r_help.out[end])))
            continue;
        while (end < r_help.out.size() &&
               (std::islower(static_cast<unsigned char>(r_help.out[end])) ||
                r_help.out[end] == '-'))
            ++end;
        advertised.insert(r_help.out.substr(i, end - i));
        i = end - 1;
    }
    std::vector<std::string> missing;
    for (const auto &option : advertised)
        if (!word_set.count(option))
            missing.push_back(option);
    h.check("61", name,
            r.rc == 0 && r.err.empty() && r_junk.rc == 0 &&
                sorted(tests::split_ws(r_junk.out)) == sorted(words) &&
                word_set.count("--help") && word_set.count("-a") &&
                word_set.count("--completions") && word_set.count("sha256") &&
                word_set.count("none") && !word_set.count("--verify") &&
                words.size() == word_set.size() && missing.empty(),
            "rc=" + std::to_string(r.rc) + "/" +
                std::to_string(r_junk.rc) + " words=" +
                std::to_string(words.size()) + " err=" + r.err +
                " missing=" + tests::join(missing, ","));

    name = "--help announces -C and --completions";
    h.check("62", name,
            r_help.rc == 0 &&
                tests::contains(r_help.out, "-C, --completions"),
            "rc=" + std::to_string(r_help.rc));

    name = "-t/--thread, -e/--exclude and -l/--list take no plural alias";
    const auto fx = root / "t63";
    tests::write(fx / "a.txt", "x\n");
    const auto empty = root / "empty.list";
    tests::write(empty, "");
    const auto r_singular = h.sum(
        {"sha256", tests::pstr(fx), "--thread=1", "--list", tests::pstr(empty)});
    const std::vector<Run> r_plural{
        h.sum({"sha256", tests::pstr(fx), "--threads=1"}),
        h.sum({"sha256", tests::pstr(fx), "--excludes=none"}),
        h.sum({"sha256", tests::pstr(fx), "--lists=" + tests::pstr(empty)}),
    };
    bool gone = true;
    for (const char *word : {"--threads", "--excludes", "--lists"})
        gone = gone && !word_set.count(word);
    bool kept = true;
    for (const char *word : {"--thread", "--exclude", "--list"})
        kept = kept && word_set.count(word);
    bool plural_all_failed = true;
    for (const auto &plural_run : r_plural)
        plural_all_failed = plural_all_failed && plural_run.rc != 0;
    h.check("63", name,
            gone && kept && r_singular.rc == 0 && plural_all_failed,
            "gone=" + std::string(gone ? "yes" : "no") + " kept=" +
                (kept ? "yes" : "no") + " singular=" +
                std::to_string(r_singular.rc));

    name = "the four subcommands are the contract: sum, verify, cmp and algo "
           "work and are advertised";
    const auto r_algo = h.run({"algo", "sha256"});
    bool advertised_stable = true;
    for (const char *command : {"sum", "verify", "cmp", "algo"})
        advertised_stable = advertised_stable && word_set.count(command) &&
                            tests::contains(r_help.out, command);
    h.check("64", name,
            advertised_stable && r_algo.rc == 0 &&
                tests::contains(r_algo.out, "Source:"),
            "rc=" + std::to_string(r_algo.rc) + " out=" + r_algo.out.substr(0, 80));
}
} // namespace tests::general

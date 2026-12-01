// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "test_harness.hpp"
#include "test_support.hpp"
#include "test_utilities.hpp"

#include <cctype>
#include <filesystem>
#include <set>
#include <string>
#include <vector>

#if !defined(_WIN32)
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace tsubakit::general
{
// ------------------------------------------------ Completion

void test_completion(tsubakit::test_instance &test)
{
    const auto &root = test.root();
    test_label label("COMPLETE");
    tsubakit::section("Completion");
    std::string name = "-C needs no subcommand, wins over argument errors, "
                       "and every --option in --help is in its list";
    const auto result = test.run({"-C"});
    const auto r_junk = test.run({"-C", "junk"});
    const auto r_help = test.run({"--help"});
    const auto words = tsubakit::split_ws(result.out);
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
    check(test, ++label, name,
          result.rc == 0 && result.err.empty() && r_junk.rc == 0 &&
              sorted(tsubakit::split_ws(r_junk.out)) == sorted(words) &&
              word_set.count("--help") && word_set.count("-a") &&
              word_set.count("--completions") && word_set.count("sha256") &&
              word_set.count("none") && !word_set.count("--verify") &&
              words.size() == word_set.size() && missing.empty(),
          "rc=" + std::to_string(result.rc) + "/" + std::to_string(r_junk.rc) +
              " words=" + std::to_string(words.size()) + " err=" + result.err +
              " missing=" + tsubakit::join(missing, ","));

    name = "--help announces -C and --completions";
    check(test, ++label, name,
          r_help.rc == 0 && tsubakit::contains(r_help.out, "-C, --completions"),
          r_help);

    name = "-t/--thread, -e/--exclude and -l/--list take no plural alias";
    const auto fx = root / "completion";
    tsubakit::write(fx / "a.txt", "x\n");
    const auto empty = root / "empty.list";
    tsubakit::write(empty, "");
    const auto r_singular =
        test.sum({"sha256", fx, "--thread=1", "--list", empty});
    const std::vector<run_result> r_plural{
        test.sum({"sha256", fx, "--threads=1"}),
        test.sum({"sha256", fx, "--excludes=none"}),
        test.sum({"sha256", fx, "--lists=" + tsubakit::pstr(empty)}),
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
    check(test, ++label, name,
          gone && kept && r_singular.rc == 0 && plural_all_failed,
          "gone=" + std::string(gone ? "yes" : "no") +
              " kept=" + (kept ? "yes" : "no") +
              " singular=" + std::to_string(r_singular.rc));

    name = "the four subcommands are the contract: sum, verify, cmp and algo "
           "work and are advertised";
    const auto r_algo = test.run({"algo", "sha256"});
    bool advertised_stable = true;
    for (const char *command : {"sum", "verify", "cmp", "algo"})
        advertised_stable = advertised_stable && word_set.count(command) &&
                            tsubakit::contains(r_help.out, command);
    check(test, ++label, name,
          advertised_stable && r_algo.rc == 0 &&
              tsubakit::contains(r_algo.out, "Source:"),
          r_algo, "out=" + r_algo.out.substr(0, 80));
}
} // namespace tsubakit::general

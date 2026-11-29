// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland
//
// The command-line arguments a provider declares, and what `algo` shows.

#include "abi.hpp"
#include "harness.hpp"

#include <filesystem>
#include <string>

namespace tests::abi
{
void test_argument_trio(Harness &h, const std::filesystem::path &root,
                        const std::filesystem::path &args_false,
                        const std::filesystem::path &args_no_script,
                        const std::filesystem::path &args_no_take)
{
    tests::section("A11-A13 The three argument symbols stand or fall together");
    auto d = staging(root, "args_false", {args_false});
    Options with_env;
    with_env.env = env_for({d});
    auto r = h.run({"-a"}, with_env);
    const auto row = provider_row(r.out, "args_false");
    h.check("A11", "need_more_args() false needs neither other symbol",
            r.rc == 0 && row && (*row)[1] == "NO",
            "rc=" + std::to_string(r.rc) + " err=" + r.err);

    const auto load_failure = [&](const std::string &label) {
        const auto dir = staging(root, label,
                                 {label == "args_no_script" ? args_no_script
                                                            : args_no_take});
        Options env;
        env.env = env_for({dir});
        return std::make_pair(
            h.run({"-a"}, env),
            dpf_error(std::errc::executable_format_error,
                      dir / module_file(label),
                      "does not export every required symbol"));
    };

    auto [r_script, want_script] = load_failure("args_no_script");
    h.check("A12", "need_more_args() true without a script fails the load",
            r_script.rc == 0 && r_script.err == want_script &&
                !tests::contains(r_script.out, "Dynamic providers"),
            "rc=" + std::to_string(r_script.rc) + " err=" + r_script.err);

    auto [r_take, want_take] = load_failure("args_no_take");
    h.check("A13", "need_more_args() true without take_args fails the load",
            r_take.rc == 0 && r_take.err == want_take &&
                !tests::contains(r_take.out, "Dynamic providers"),
            "rc=" + std::to_string(r_take.rc) + " err=" + r_take.err);
}

void test_algo_output(Harness &h, const std::filesystem::path &root,
                      const std::filesystem::path &info,
                      const std::filesystem::path &args_bad,
                      const std::filesystem::path &args)
{
    tests::section("A14-A17 What `algo` and `-a` show about a module");
    auto d = staging(root, "info", {info});
    Options with_env;
    with_env.env = env_for({d});
    auto r = h.run({"algo", "info"}, with_env);
    const std::string want =
        "Source:     " + tests::pstr(d / module_file("info")) +
        "\nDigest:     8 hex\nKey:        none\nOrigin:     "
        "https://example.org/x\n";
    h.check("A14",
            "algo info is printed verbatim under tsubaki's Source line",
            r.rc == 0 && r.out == want, "rc=" + std::to_string(r.rc) +
                                            " out=" + r.out);

    d = staging(root, "args_bad", {args_bad});
    with_env.env = env_for({d});
    r = h.run({"algo", "args_bad"}, with_env);
    h.check("A15", "algo prints a broken script without parsing it",
            r.rc == 0 &&
                tests::contains(r.out, "ArgParser script:\nthis is not a "
                                       "script {\n"),
            "rc=" + std::to_string(r.rc) + " out=" + r.out + " err=" + r.err);

    d = staging(root, "args", {args});
    with_env.env = env_for({d});
    r = h.run({"-a"}, with_env);
    const auto row = provider_row(r.out, "args");
    h.check("A16", "a module that takes arguments is listed as EXTRA ARGS YES",
            row && (*row)[1] == "YES",
            "row=" + (row ? tests::join(*row, " ") : "missing"));

    r = h.run({"-C"}, with_env);
    const auto words = tests::split_ws(r.out);
    bool has_name = false;
    bool has_switch = false;
    for (const auto &word : words)
    {
        has_name = has_name || word == "args";
        has_switch = has_switch || word == "-L";
    }
    h.check("A17", "completion offers the provider name and its switch",
            r.rc == 0 && has_name && has_switch,
            "rc=" + std::to_string(r.rc));
}

void test_argument_handling(Harness &h, const std::filesystem::path &root,
                            const std::filesystem::path &args,
                            const std::filesystem::path &args_reject,
                            const std::filesystem::path &args_bad,
                            const std::filesystem::path &args_null)
{
    tests::section("A18-A22 Arguments the script declares");
    const auto f = tests::write(root / "a18.txt", "hello\n");
    auto d = staging(root, "args", {args});
    Options with_env;
    with_env.env = env_for({d});

    auto r = h.sum({"args", tests::pstr(f), "-L", "128"}, with_env);
    h.check("A18", "a parsed option value reaches take_args",
            r.rc == 0 && tests::contains(r.out, "0000abc60080"),
            "rc=" + std::to_string(r.rc) + " out=" + r.out + " err=" + r.err);

    r = h.sum({"args", tests::pstr(f), "-L", "5"}, with_env);
    h.check("A18b", "a different value changes what the module computes",
            r.rc == 0 && tests::contains(r.out, "0000abc60005"),
            "rc=" + std::to_string(r.rc) + " out=" + r.out);

    r = h.sum({"args", tests::pstr(f)}, with_env);
    h.check("A19", "a missing required value is tsubaki's own error",
            r.rc == 64 &&
                tests::contains(r.err,
                                "Not enough values for the option: lev@dynamic") &&
                r.out.empty(),
            "rc=" + std::to_string(r.rc) + " out=" + r.out + " err=" + r.err);

    r = h.sum({"args", tests::pstr(f), "-L", "1", "-L", "2"}, with_env);
    h.check("A20", "the declared maximum is enforced before take_args runs",
            r.rc == 64 &&
                tests::contains(r.err,
                                "Too many values for the option: lev@dynamic") &&
                r.out.empty(),
            "rc=" + std::to_string(r.rc) + " out=" + r.out + " err=" + r.err);

    d = staging(root, "args_reject", {args_reject});
    with_env.env = env_for({d});
    r = h.sum({"args_reject", tests::pstr(f), "-L", "5"}, with_env);
    h.check("A21", "a message from take_args becomes the error, status 64",
            r.rc == 64 && tests::starts_with(r.err, "bad combination") &&
                r.out.empty(),
            "rc=" + std::to_string(r.rc) + " out=" + r.out + " err=" + r.err);

    d = staging(root, "args_bad_script", {args_bad});
    with_env.env = env_for({d});
    r = h.sum({"args_bad", tests::pstr(f)}, with_env);
    h.check("A22", "a script the library cannot parse is fatal, status 70",
            r.rc == 70 &&
                tests::contains(r.err,
                                "failed to check the arguments required by the "
                                "dynamic provider"),
            "rc=" + std::to_string(r.rc) + " err=" + r.err);

    d = staging(root, "args_null_script", {args_null});
    with_env.env = env_for({d});
    r = h.sum({"args_null_script", tests::pstr(f)}, with_env);
    const auto r_algo = h.run({"algo", "args_null_script"}, with_env);
    h.check("A22b", "a null script is fatal on both the sum and algo paths",
            r.rc == 70 && r_algo.rc == 70 &&
                tests::contains(r_algo.err,
                                "didn't define the ArgParser script"),
            "sum rc=" + std::to_string(r.rc) + " algo rc=" +
                std::to_string(r_algo.rc) + " algo err=" + r_algo.err);
}
} // namespace tests::abi

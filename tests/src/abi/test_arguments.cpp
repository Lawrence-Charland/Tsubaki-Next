// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland
//
// The command-line arguments a provider declares, and what `algo` shows.

#include "test_abi.hpp"
#include "test_harness.hpp"
#include "test_utilities.hpp"

#include <filesystem>
#include <string>

namespace tsubakit::abi
{
void test_argument_trio(test_instance &test,
                        const std::filesystem::path &args_false,
                        const std::filesystem::path &args_no_script,
                        const std::filesystem::path &args_no_take)
{
    const auto &root = test.root();
    test_label label("SYMBOLS");
    tsubakit::section("The three argument symbols stand or fall together");
    auto staged = staging(root, "args_false", {args_false});
    run_options with_env;
    with_env.env = env_for({staged});
    auto result = test.run({"-a"}, with_env);
    const auto row = provider_row(result.out, "args_false");
    check(test, ++label, "need_more_args() false needs neither other symbol",
          result.rc == 0 && row && (*row)[1] == "NO", result);

    const auto load_failure = [&](const std::string &label) {
        const auto dir = staging(root, label,
                                 {label == "args_no_script" ? args_no_script
                                                            : args_no_take});
        run_options env;
        env.env = env_for({dir});
        return std::make_pair(
            test.run({"-a"}, env),
            dpf_error(std::errc::executable_format_error,
                      dir / module_file(label),
                      "does not export every required symbol"));
    };

    auto [r_script, want_script] = load_failure("args_no_script");
    check(test, ++label,
          "need_more_args() true without a script fails the load",
          r_script.rc == 0 && r_script.err == want_script &&
              !tsubakit::contains(r_script.out, "Dynamic providers"),
          r_script);

    auto [r_take, want_take] = load_failure("args_no_take");
    check(test, ++label,
          "need_more_args() true without take_args fails the load",
          r_take.rc == 0 && r_take.err == want_take &&
              !tsubakit::contains(r_take.out, "Dynamic providers"),
          r_take);
}

void test_algo_output(test_instance &test,
                      const std::filesystem::path &info,
                      const std::filesystem::path &args_bad,
                      const std::filesystem::path &args)
{
    const auto &root = test.root();
    test_label label("ALGO");
    tsubakit::section("What `algo` and `-a` show about a module");
    auto staged = staging(root, "info", {info});
    run_options with_env;
    with_env.env = env_for({staged});
    auto result = test.run({"algo", "info"}, with_env);
    const std::string want =
        "Source:     " + tsubakit::pstr(staged / module_file("info")) +
        "\nDigest:     8 hex\nKey:        none\nOrigin:     "
        "https://example.org/x\n";
    check(test, ++label,
          "algo info is printed verbatim under tsubaki's Source line",
          result.rc == 0 && result.out == want, result);

    staged = staging(root, "args_bad", {args_bad});
    with_env.env = env_for({staged});
    result = test.run({"algo", "args_bad"}, with_env);
    check(test, ++label, "algo prints a broken script without parsing it",
          result.rc == 0 &&
              tsubakit::contains(result.out, "ArgParser script:\nthis is not a "
                                             "script {\n"),
          result);

    staged = staging(root, "args", {args});
    with_env.env = env_for({staged});
    result = test.run({"-a"}, with_env);
    const auto row = provider_row(result.out, "args");
    check(test, ++label,
          "a module that takes arguments is listed as EXTRA ARGS YES",
          row && (*row)[1] == "YES",
          "row=" + (row ? tsubakit::join(*row, " ") : "missing"));

    result = test.run({"-C"}, with_env);
    const auto words = tsubakit::split_ws(result.out);
    bool has_name = false;
    bool has_switch = false;
    for (const auto &word : words)
    {
        has_name = has_name || word == "args";
        has_switch = has_switch || word == "-L";
    }
    check(test, ++label, "completion offers the provider name and its switch",
          result.rc == 0 && has_name && has_switch, result);
}

void test_argument_handling(test_instance &test,
                            const std::filesystem::path &args,
                            const std::filesystem::path &args_reject,
                            const std::filesystem::path &args_bad,
                            const std::filesystem::path &args_null)
{
    const auto &root = test.root();
    test_label label("ARGS");
    tsubakit::section("Arguments the script declares");
    const auto file = tsubakit::write(root / "args.txt", "hello\n");
    auto staged = staging(root, "args", {args});
    run_options with_env;
    with_env.env = env_for({staged});

    auto result = test.sum({"args", file, "-L", "128"}, with_env);
    check(test, ++label, "a parsed option value reaches take_args",
          result.rc == 0 && tsubakit::contains(result.out, "0000abc60080"),
          result);

    result = test.sum({"args", file, "-L", "5"}, with_env);
    check(test, ++label, "a different value changes what the module computes",
          result.rc == 0 && tsubakit::contains(result.out, "0000abc60005"),
          result);

    const auto listing = root / "args-list.txt";
    test.sum({"args", file, "-L", "128", "-o", listing}, with_env);
    tsubakit::write(listing, tsubakit::read_file(listing) +
                                 "# Argument: '-L'\n# Argument: '128'\n");
    result = test.verify({listing, "-o", "-"}, with_env);
    check(test, ++label,
          "Argument headers replay the provider's parameters in file order",
          result.rc == 0 && tsubakit::field(result.out, "Changed") == "0",
          result, " changed=" + tsubakit::field(result.out, "Changed"));

    result = test.sum({"args", file}, with_env);
    check(
        test, ++label, "a missing required value is tsubaki's own error",
        result.rc == 64 &&
            tsubakit::contains(
                result.err, "Not enough values for the option: lev@dynamic") &&
            result.out.empty(),
        result);

    result = test.sum({"args", file, "-L", "1", "-L", "2"}, with_env);
    check(test, ++label,
          "the declared maximum is enforced before take_args runs",
          result.rc == 64 &&
              tsubakit::contains(
                  result.err, "Too many values for the option: lev@dynamic") &&
              result.out.empty(),
          result);

    staged = staging(root, "args_reject", {args_reject});
    with_env.env = env_for({staged});
    result = test.sum({"args_reject", file, "-L", "5"}, with_env);
    check(test, ++label,
          "a message from take_args becomes the error, status 64",
          result.rc == 64 &&
              tsubakit::starts_with(result.err, "bad combination") &&
              result.out.empty(),
          result);

    staged = staging(root, "args_bad_script", {args_bad});
    with_env.env = env_for({staged});
    result = test.sum({"args_bad", file}, with_env);
    check(test, ++label,
          "a script the library cannot parse is fatal, status 70",
          result.rc == 70 &&
              tsubakit::contains(
                  result.err, "failed to check the arguments required by the "
                              "dynamic provider"),
          result);

    staged = staging(root, "args_null_script", {args_null});
    with_env.env = env_for({staged});
    result = test.sum({"args_null_script", file}, with_env);
    const auto r_algo = test.run({"algo", "args_null_script"}, with_env);
    check(test, ++label,
          "a null script is fatal on both the sum and algo paths",
          result.rc == 70 && r_algo.rc == 70 &&
              tsubakit::contains(r_algo.err,
                                 "didn't define the ArgParser script"),
          "sum rc=" + std::to_string(result.rc) + " algo rc=" +
              std::to_string(r_algo.rc) + " algo err=" + r_algo.err);
}
} // namespace tsubakit::abi

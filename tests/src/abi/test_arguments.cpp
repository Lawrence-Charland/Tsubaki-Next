// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland
// Assisted by DeepSeek.
//
// The command-line arguments a provider declares, and what `algo` shows.

#include "test_abi.hpp"
#include "test_harness.hpp"
#include "test_utilities.hpp"

#include <filesystem>
#include <string>

namespace tsubakit::abi
{
TEST_F(abi_test, argument_trio)
{
    const auto &root = test.root();
    auto staged = staging(root, "args_false", {mods.at("args_false")});
    run_options with_env;
    with_env.env = env_for({staged});
    auto result = test.run({"-a"}, with_env);
    const auto row = provider_row(result.out, "args_false");
    EXPECT_TRUE(result.rc == 0 && row && (*row)[1] == "NO")
        << "need_more_args() false needs neither other symbol | " << result;

    const auto load_failure = [&](const std::string &label)
    {
        const auto dir =
            staging(root, label,
                    {label == "args_no_script" ? mods.at("args_no_script")
                                               : mods.at("args_no_take")});
        run_options env;
        env.env = env_for({dir});
        return std::make_pair(
            test.run({"-a"}, env),
            dpf_error(std::errc::executable_format_error,
                      dir / module_file(label),
                      "does not export every required symbol"));
    };

    auto [r_script, want_script] = load_failure("args_no_script");
    EXPECT_TRUE(r_script.rc == 0 && r_script.err == want_script &&
                !provider_row(r_script.out, "args_no_script"))
        << "need_more_args() true without a script fails the load | "
        << r_script;

    auto [r_take, want_take] = load_failure("args_no_take");
    EXPECT_TRUE(r_take.rc == 0 && r_take.err == want_take &&
                !provider_row(r_take.out, "args_no_take"))
        << "need_more_args() true without take_args fails the load | "
        << r_take;
}

TEST_F(abi_test, algo_output)
{
    const auto &root = test.root();
    auto staged = staging(root, "info", {mods.at("info")});
    run_options with_env;
    with_env.env = env_for({staged});
    auto result = test.run({"algo", "info"}, with_env);
    const std::string want =
        "Source:     " + tsubakit::pstr(staged / module_file("info")) +
        "\nDigest:     8 hex\nKey:        none\nOrigin:     "
        "https://example.org/x\n";
    EXPECT_TRUE(result.rc == 0 && result.out == want)
        << "algo info is printed verbatim under tsubaki's Source line | "
        << result;

    staged = staging(root, "args_bad", {mods.at("args_bad")});
    with_env.env = env_for({staged});
    result = test.run({"algo", "args_bad"}, with_env);
    EXPECT_TRUE(result.rc == 0 &&
                tsubakit::contains(result.out,
                                   "ArgParser script:\nthis is not a script "
                                   "{\n"))
        << "algo prints a broken script without parsing it | " << result;

    staged = staging(root, "args", {mods.at("args")});
    with_env.env = env_for({staged});
    result = test.run({"-a"}, with_env);
    const auto row = provider_row(result.out, "args");
    EXPECT_TRUE(row && (*row)[1] == "YES")
        << "a module that takes arguments is listed as EXTRA ARGS YES | "
        << "row=" << (row ? tsubakit::join(*row, " ") : "missing");
}

TEST_F(abi_test, argument_handling)
{
    const auto &root = test.root();
    const auto file = tsubakit::write(root / "args.txt", "hello\n");
    auto staged = staging(root, "args", {mods.at("args")});
    run_options with_env;
    with_env.env = env_for({staged});

    auto result = test.sum({"args", file, "-L", "128"}, with_env);
    EXPECT_TRUE(result.rc == 0 &&
                tsubakit::contains(result.out, "0000abc60080"))
        << "a parsed option value reaches take_args | " << result;

    result = test.sum({"args", file, "-L", "5"}, with_env);
    EXPECT_TRUE(result.rc == 0 &&
                tsubakit::contains(result.out, "0000abc60005"))
        << "a different value changes what the module computes | " << result;

    const auto listing = root / "args-list.txt";
    test.sum({"args", file, "-L", "128", "-o", listing}, with_env);
    tsubakit::write(listing, tsubakit::read_file(listing) +
                                 "# Argument: '-L'\n# Argument: '128'\n");
    result = test.verify({listing, "-o", "-"}, with_env);
    EXPECT_TRUE(result.rc == 0 && tsubakit::field(result.out, "Changed") == "0")
        << "Argument headers replay the provider's parameters in file order | "
        << result;

    result = test.sum({"args", file}, with_env);
    EXPECT_TRUE(
        result.rc == 64 &&
        tsubakit::contains(result.err,
                           "Not enough values for the option: lev@dynamic") &&
        result.out.empty())
        << "a missing required value is tsubaki's own error | " << result;

    result = test.sum({"args", file, "-L", "1", "-L", "2"}, with_env);
    EXPECT_TRUE(
        result.rc == 64 &&
        tsubakit::contains(result.err,
                           "Too many values for the option: lev@dynamic") &&
        result.out.empty())
        << "the declared maximum is enforced before take_args runs | "
        << result;

    staged = staging(root, "args_reject", {mods.at("args_reject")});
    with_env.env = env_for({staged});
    result = test.sum({"args_reject", file, "-L", "5"}, with_env);
    EXPECT_TRUE(result.rc == 64 &&
                tsubakit::starts_with(result.err, "bad combination") &&
                result.out.empty())
        << "a message from take_args becomes the error, status 64 | " << result;

    staged = staging(root, "args_bad_script", {mods.at("args_bad")});
    with_env.env = env_for({staged});
    result = test.sum({"args_bad", file}, with_env);
    EXPECT_TRUE(
        result.rc == 70 &&
        tsubakit::contains(
            result.err,
            "failed to check the arguments required by the dynamic provider"))
        << "a script the library cannot parse is fatal, status 70 | " << result;

    staged = staging(root, "args_null_script", {mods.at("args_null")});
    with_env.env = env_for({staged});
    result = test.sum({"args_null_script", file}, with_env);
    const auto r_algo = test.run({"algo", "args_null_script"}, with_env);
    EXPECT_TRUE(
        result.rc == 70 && r_algo.rc == 70 &&
        tsubakit::contains(r_algo.err, "didn't define the ArgParser script"))
        << "a null script is fatal on both the sum and algo paths | "
        << "sum=" << result << " algo=" << r_algo;
}
} // namespace tsubakit::abi

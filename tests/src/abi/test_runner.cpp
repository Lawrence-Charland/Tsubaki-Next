// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland
//
// Black-box provider ABI tests: each case builds a real module from
// include/dynamic_provider_header.hpp and loads it into a child process.
//
// What cannot live here: memory ownership, `noexcept` and cross-allocator free
// are contract rules with no observable byte pattern. They are checked by
// reading the code, not by running it.

#include "test_abi.hpp"
#include "test_harness.hpp"
#include "test_suites.hpp"

#include <iostream>
#include <map>
#include <string>

namespace
{
using tsubakit::abi::builder;
using tsubakit::abi::module;

std::map<std::string, std::filesystem::path>
build_all(builder &module_builder, tsubakit::test_instance &test)
{
    namespace abi = tsubakit::abi;
    std::map<std::string, std::filesystem::path> mods;
    const auto build = [&](const std::string &name, const std::string &source)
    { return module_builder.build(test, name, source); };
    mods["plain"] = build(
        "plain", module("plain", {abi::block_digest("0000abc1")}));

    mods["alt"] =
        build("alt", module("alt", {abi::block_digest("0000abcd")}));

    mods["unkeyed_false"] = build(
        "unkeyed_false",
        module("unkeyed_false",
               {abi::block_is_keyed(false), abi::block_digest("0000abc2")}));

    mods["laxness"] = build(
        "laxness", module("laxness", {abi::block_is_keyed(false),
                                      abi::block_check_key(0),
                                      abi::block_digest_key_length("0000abc2")}));

    mods["keyed"] = build(
        "keyed", module("keyed", {abi::block_is_keyed(true),
                                  abi::block_check_key(4),
                                  abi::block_digest_key_length("0000abc3")}));

    mods["keyed_no_check"] = build(
        "keyed_no_check",
        module("keyed_no_check",
               {abi::block_is_keyed(true), abi::block_digest("0000abc4")}));

    mods["shadow"] =
        build("shadow", module("sha256", {abi::block_digest("0000abc5")}));

    mods["old_abi"] =
        build("old_abi", module("old_abi", {abi::block_digest("0000abf0")}, 2));

    mods["dupe_a"] =
        build("dupe_a", module("dupe", {abi::block_digest("0000d00a")}));
    mods["dupe_b"] =
        build("dupe_b", module("dupe", {abi::block_digest("0000d00b")}));

    mods["info"] = build(
        "info", module("info", {abi::block_algo_info("Digest:     8 hex\\n"
                                                    "Key:        none\\n"
                                                    "Origin:     "
                                                    "https://example.org/x"),
                                abi::block_digest("0000abce")}));

    mods["args_false"] = build(
        "args_false",
        module("args_false",
               {abi::block_need_args(false), abi::block_digest("0000abcb")}));

    mods["args_no_script"] = build(
        "args_no_script",
        module("args_no_script",
               {abi::block_need_args(true), abi::block_digest("0000abca")}));

    mods["args_no_take"] = build(
        "args_no_take",
        module("args_no_take",
               {abi::block_need_args(true),
                abi::block_arg_def(abi::args_script),
                abi::block_digest("0000abc9")}));

    mods["args_bad"] = build(
        "args_bad",
        module("args_bad", {abi::block_need_args(true),
                            abi::block_arg_def("this is not a script {"),
                            abi::block_take_args(),
                            abi::block_digest("0000abc8")}));

    mods["args_null"] = build(
        "args_null_script",
        module("args_null_script",
               {abi::block_need_args(true),
                abi::block_arg_def(std::nullopt), abi::block_take_args(),
                abi::block_digest("0000abc7")}));

    mods["args_reject"] = build(
        "args_reject",
        module("args_reject",
               {abi::block_need_args(true),
                abi::block_arg_def(abi::args_script),
                abi::block_take_args("bad combination"),
                abi::block_digest("0000abc6")}));

    mods["args"] = build(
        "args",
        module("args",
               {abi::block_algo_info("Digest:     8 hex\\nKey:        none"),
                abi::block_need_args(true),
                abi::block_arg_def(abi::args_script),
                R"(    static unsigned g_lev = 0;

    const char *tsubaki_take_args(tsubaki_pass_content *c,
                                  size_t n) noexcept
    {
        if (n == 0 || c[0].contentc == 0)
            return "level missing";
        g_lev = static_cast<unsigned>(
            std::strtoul(c[0].contentv[0], nullptr, 10));
        return "";
    }

    tsubaki_checksum_result tsubaki_checksum_file(const char *path,
                                                  const char *,
                                                  size_t) noexcept
    {
        tsubaki_checksum_result r{};
        std::FILE *f = std::fopen(path, "rb");
        if (!f) { r.errcode = errno; return r; }
        std::fclose(f);
        std::snprintf(r.result, sizeof r.result, "0000abc6%04x",
                      g_lev & 0xffffu);
        return r;
    }
)"}));

    mods["fails"] = build(
        "fails",
        module("fails",
               {R"(    tsubaki_checksum_result tsubaki_checksum_file(const char *path,
                                                  const char *,
                                                  size_t) noexcept
    {
        tsubaki_checksum_result r{};
        std::FILE *f = std::fopen(path, "rb");
        if (!f) { r.errcode = errno; return r; }
        std::fclose(f);
        if (std::strstr(path, "bad"))
        {
            r.errcode = EACCES;
            return r;
        }
        std::snprintf(r.result, sizeof r.result, "0000abcf");
        return r;
    }
)"}));

    mods["wide"] = build(
        "wide",
        module("wide",
               {R"(    tsubaki_checksum_result tsubaki_checksum_file(const char *,
                                                  const char *,
                                                  size_t) noexcept
    {
        tsubaki_checksum_result r{};
        for (int i = 0; i < 256; ++i)
            r.result[i] = "0123456789abcdef"[i % 16];
        r.result[256] = 0;
        return r;
    }
)"}));
    return mods;
}
} // namespace

int run_abi(const char *argv0, const std::string &compiler)
{
    namespace abi = tsubakit::abi;
    if (compiler.empty())
    {
        std::cerr << "no C++ compiler found; the ABI suite needs one. "
                     "Pass --cxx or set CXX=/path/to/c++."
                  << '\n';
        return tsubakit::incomplete;
    }
    tsubakit::test_instance test(argv0);
    std::cout << "tsubaki: " << argv0 << '\n';
    std::cout << "compiler: " << compiler << '\n';

    std::map<std::string, std::filesystem::path> mods;
    try
    {
        builder module_builder(compiler, test.root() / "mods",
                               TSUBAKI_INCLUDE_DIR);
        mods = build_all(module_builder, test);
    }
    catch (const abi::build_error &e)
    {
        std::cerr << "Error: a fixture failed to compile: " << e.what()
                  << '\n';
        return 1;
    }

    abi::test_minimal_module(test, mods.at("plain"));
    abi::test_key_switch(test, mods.at("unkeyed_false"),
                         mods.at("laxness"));
    abi::test_keyed_module(test, mods.at("keyed"),
                           mods.at("keyed_no_check"));
    abi::test_abi_version(test, mods.at("old_abi"));
    abi::test_builtin_shadow(test, mods.at("shadow"));
    abi::test_scan(test, mods.at("plain"), mods.at("alt"),
                   mods.at("dupe_a"), mods.at("dupe_b"));
    abi::test_argument_trio(test, mods.at("args_false"),
                            mods.at("args_no_script"),
                            mods.at("args_no_take"));
    abi::test_algo_output(test, mods.at("info"), mods.at("args_bad"),
                          mods.at("args"));
    abi::test_argument_handling(test, mods.at("args"),
                                mods.at("args_reject"),
                                mods.at("args_bad"),
                                mods.at("args_null"));
    abi::test_digest_crossing(test, mods.at("fails"), mods.at("keyed"),
                              mods.at("wide"), mods.at("args"));
    abi::test_one_scan(test, mods.at("shadow"),
                       mods.at("keyed_no_check"));
    return tsubakit::report(test);
}

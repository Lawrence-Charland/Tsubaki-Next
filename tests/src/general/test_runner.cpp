// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "test_harness.hpp"
#include "test_support.hpp"
#include "test_suites.hpp"

#include <iostream>
#include <string>

int run_general(const char *argv0, const std::string &)
{
    using namespace tsubakit::general;
    tsubakit::test_instance test(argv0);
    std::cout << "tsubaki: " << argv0 << std::endl;
    const auto &root = test.root();
    test_basic(test, root);
    test_excludes(test, root);
    test_lists(test, root);
    test_error_paths(test, root);
    test_algorithms_and_streams(test, root);
    test_paths_and_report(test, root);
    test_subcommands_and_exit_codes(test, root);
    test_key_lengths(test, root);
    test_key_files(test, root);
    test_special_files(test, root);
    test_verify(test, root);
    test_cmp(test, root);
    test_manifest_lines(test, root);
    test_stdout_output(test, root);
    test_use_algo(test, root);
    test_verify_streams(test, root);
    test_text_key(test, root);
    test_completion(test, root);
    test_crlf(test, root);
    return tsubakit::report(test);
}

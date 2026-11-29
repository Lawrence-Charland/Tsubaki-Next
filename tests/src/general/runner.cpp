// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "harness.hpp"
#include "support.hpp"

#include <iostream>

int run_general(const char *argv0)
{
    using namespace tests::general;
    tests::Harness h(argv0);
    std::cout << "tsubaki: " << argv0 << std::endl;
    const auto &root = h.root();
    test_basic(h, root);
    test_excludes(h, root);
    test_lists(h, root);
    test_error_paths(h, root);
    test_algorithms_and_streams(h, root);
    test_paths_and_report(h, root);
    test_subcommands_and_exit_codes(h, root);
    test_key_lengths(h, root);
    test_key_files(h, root);
    test_special_files(h, root);
    test_verify(h, root);
    test_cmp(h, root);
    test_manifest_lines(h, root);
    test_stdout_output(h, root);
    test_use_algo(h, root);
    test_verify_streams(h, root);
    test_text_key(h, root);
    test_completion(h, root);
    test_crlf(h, root);
    return h.report();
}

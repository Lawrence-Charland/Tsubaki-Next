// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "test_harness.hpp"
#include "test_suites.hpp"
#include "test_support.hpp"

#include <iostream>
#include <string>

int run_general(const char *argv0, const std::string &)
{
    using namespace tsubakit::general;
    tsubakit::test_instance test(argv0);
    std::cout << "tsubaki: " << argv0 << std::endl;
    const auto &root = test.root();
#define GENERAL_TESTER_RUN(name) test_##name(test, root);
    GENERAL_TESTER_LIST(GENERAL_TESTER_RUN)
#undef GENERAL_TESTER_RUN
    return tsubakit::report(test);
}

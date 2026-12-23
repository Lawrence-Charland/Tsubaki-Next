// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland
// Assisted by DeepSeek.

#include "test_harness.hpp"
#include "test_support.hpp"
#include "test_utilities.hpp"

#include <string>

namespace tsubakit::general
{
TEST_F(general_test, dynamic_providers)
{
    const auto missing = test.root() / "no-such-provider-dir";
    tsubakit::run_options env;
    env.env = {{"TSUBAKI_DYNAMIC_PROVIDER_PATHS", missing.generic_string()}};

    const auto scanned = test.run({"algo", "sha256"}, env);
    EXPECT_TRUE(scanned.rc == 0 &&
                tsubakit::contains(scanned.err, "DPF Error:  "))
        << "a missing provider directory is a DPF Error reported on stderr | "
        << scanned;

    const auto skipped = test.run({"algo", "sha256", "--restrict"}, env);
    EXPECT_TRUE(skipped.rc == 0 &&
                !tsubakit::contains(skipped.err, "DPF Error:  ") &&
                skipped.out == scanned.out)
        << "--restrict skips the scan even when the variable names a "
           "directory | "
        << skipped;

    const auto legacy = test.run({"algo", "sha256", "--no-dpf"}, env);
    EXPECT_TRUE(legacy.rc == 0 &&
                !tsubakit::contains(legacy.err, "DPF Error:  ") &&
                legacy.out == scanned.out)
        << "--no-dpf is still accepted as the earlier spelling | " << legacy;
}
} // namespace tsubakit::general

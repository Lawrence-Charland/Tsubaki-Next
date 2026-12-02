// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "test_harness.hpp"
#include "test_support.hpp"
#include "test_utilities.hpp"

#include <string>

namespace tsubakit::general
{
// ------------------------------------------------ Dynamic providers

void test_dpf(tsubakit::test_instance &test)
{
    test_label label("DPF");
    tsubakit::section("Dynamic providers");
    const auto missing = test.root() / "no-such-provider-dir";
    tsubakit::run_options env;
    env.env = {{"TSUBAKI_DYNAMIC_PROVIDER_PATHS", missing.generic_string()}};

    std::string name =
        "a missing provider directory is a DPF Error reported on stderr";
    const auto scanned = test.run({"algo", "sha256"}, env);
    check(test, ++label, name,
          scanned.rc == 0 && tsubakit::contains(scanned.err, "DPF Error:"),
          scanned);

    name = "--no-dpf skips the scan even when the variable names a directory";
    const auto skipped = test.run({"algo", "sha256", "--no-dpf"}, env);
    check(test, ++label, name,
          skipped.rc == 0 && !tsubakit::contains(skipped.err, "DPF Error:") &&
              skipped.out == scanned.out,
          skipped);
}
} // namespace tsubakit::general

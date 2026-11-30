// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland
//
// The entry points the driver dispatches to, one per suite.

#ifndef TSUBAKI_TESTS_SUITES_HPP
#define TSUBAKI_TESTS_SUITES_HPP

#include <string>

// Only the ABI suite reads the compiler; the others ignore it.
int run_general(const char *argv0, const std::string &compiler);
int run_abi(const char *argv0, const std::string &compiler);
int run_differential(const char *argv0, const std::string &compiler);

#endif

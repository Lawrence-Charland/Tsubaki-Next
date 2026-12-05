// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "core_functions.hpp"
#include "exit_codes.hpp"
#if defined(_WIN32)
#include "utilities.hpp"
#endif

#include <exception>
#include <iostream>
#include <string>
#include <vector>
#if defined(_WIN32)
#include <filesystem>
#endif

#if defined(_WIN32)
int wmain(int argc, wchar_t **argv)
#else
int main(int argc, char **argv)
#endif
{
    try
    {
#if defined(_WIN32)
        std::vector<std::string> args;
        args.reserve(static_cast<size_t>(argc));
        for (int i = 0; i < argc; ++i)
            args.push_back(
                tsubaki::from_fs_path(std::filesystem::path(argv[i])));
#else
        std::vector<std::string> args(argv, argv + argc);
#endif
        return tsubaki::tsubaki_entrance(args, std::cin, std::cout, std::cerr,
                                         std::clog);
    }
    catch (const std::exception &e)
    {
        std::cerr << "Unexpected error: " << e.what() << std::endl;
        return TSUBAKI_UNEXPECTED;
    }
}

// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland
// Assisted by DeepSeek.

#include "test_abi.hpp"
#include "test_harness.hpp"
#include "test_utilities.hpp"

#include <cstdlib>
#include <system_error>

namespace tsubakit::abi
{
std::string module_file(const std::string &name)
{
    return name + ext;
}

std::filesystem::path fixture(const std::string &name)
{
    return std::filesystem::path(TSUBAKI_ABI_FIXTURE_DIR) / module_file(name);
}

bool dpf_error_matches(const std::string &err, std::errc code,
                       const std::filesystem::path &module,
                       const std::string &why)
{
    const std::error_code ec = std::make_error_code(code);
    const std::string prefix = "DPF Error:  Value: " +
                               std::to_string(ec.value()) +
                               ", Message: " + ec.message() +
                               ", Operation: loading ";
    return tsubakit::split_lines(err).size() == 1 &&
           tsubakit::starts_with(err, prefix) &&
           tsubakit::contains(err, tsubakit::pstr(module)) &&
           tsubakit::contains(err, why) && tsubakit::ends_with(err, "\n");
}

std::filesystem::path staging(const std::filesystem::path &root,
                              const std::string &label,
                              const std::vector<std::filesystem::path> &mods)
{
    const auto dir = root / "load" / label;
    std::filesystem::create_directories(dir);
    for (const auto &so : mods)
        std::filesystem::copy_file(
            so, dir / so.filename(),
            std::filesystem::copy_options::overwrite_existing);
    return dir;
}

std::vector<std::pair<std::string, std::string>>
env_for(const std::vector<std::filesystem::path> &dirs)
{
    std::string joined;
    for (const auto &dir : dirs)
    {
        if (!joined.empty())
            joined.push_back(path_separator);
        joined += tsubakit::pstr(dir);
    }
    return {{"TSUBAKI_DYNAMIC_PROVIDER_PATHS", joined}};
}

std::optional<std::vector<std::string>> provider_row(const std::string &text,
                                                     const std::string &name)
{
    for (const auto &line : tsubakit::split_lines(text))
    {
        const auto cells = tsubakit::split_ws(line);
        if (cells.size() >= 4 && cells.front() == name)
        {
            std::vector<std::string> rest(cells.begin() + 3, cells.end());
            return std::vector<std::string>{cells[1], cells[2],
                                            tsubakit::join(rest, " ")};
        }
    }
    return std::nullopt;
}

std::optional<int> loaded_count(const std::string &text)
{
    for (const auto &line : tsubakit::split_lines(text))
    {
        if (!tsubakit::starts_with(line, "(") ||
            !tsubakit::contains(line, "dynamic algorithms loaded"))
            continue;
        const auto fields = tsubakit::split_ws(line.substr(1));
        if (!fields.empty())
            return std::atoi(fields.front().c_str());
    }
    return std::nullopt;
}
} // namespace tsubakit::abi

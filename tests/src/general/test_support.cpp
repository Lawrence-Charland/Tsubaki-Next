// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "test_support.hpp"
#include "test_utilities.hpp"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <sstream>

namespace tsubakit::general
{
std::string skip_reason(const std::string &needs)
{
    return "Windows has no " + needs;
}

std::string read_text(const std::filesystem::path &path)
{
    std::ifstream in(path, std::ios::binary);
    std::ostringstream text;
    text << in.rdbuf();
    const std::string bytes = text.str();
    std::string folded;
    folded.reserve(bytes.size());
    for (std::size_t i = 0; i < bytes.size(); ++i)
    {
        if (bytes[i] == '\r' && i + 1 < bytes.size() && bytes[i + 1] == '\n')
            continue;
        folded.push_back(bytes[i]);
    }
    return folded;
}

std::vector<std::string> body_lines(const std::string &text)
{
    std::vector<std::string> out;
    for (const auto &line : split_lines(text))
        if (!line.empty() && !starts_with(line, "#"))
            out.push_back(line);
    return out;
}

std::size_t count_of(const std::string &text, const std::string &needle)
{
    std::size_t hits = 0;
    for (std::size_t at = text.find(needle); at != std::string::npos;
         at = text.find(needle, at + needle.size()))
        ++hits;
    return hits;
}

std::pair<std::string, std::string> head_tail(const std::string &line)
{
    const auto first = line.find_first_not_of(" \t");
    if (first == std::string::npos)
        return {};
    const auto end = line.find_first_of(" \t", first);
    if (end == std::string::npos)
        return {line.substr(first), ""};
    const auto rest = line.find_first_not_of(" \t", end);
    return {line.substr(first, end - first),
            rest == std::string::npos ? std::string{} : line.substr(rest)};
}

std::vector<std::string> lines_starting_with(const std::string &text,
                                             const std::string &prefix)
{
    std::vector<std::string> out;
    for (const auto &line : split_lines(text))
        if (starts_with(line, prefix))
            out.push_back(line);
    return out;
}

std::string random_bytes(std::size_t count)
{
    // A fixed LCG: the bytes only have to be varied, not unpredictable.
    std::string bytes;
    bytes.reserve(count);
    std::uint32_t state = 0x9e3779b9u;
    for (std::size_t i = 0; i < count; ++i)
    {
        state = state * 1664525u + 1013904223u;
        bytes.push_back(static_cast<char>(state >> 24));
    }
    return bytes;
}

std::string repeat(const std::string &text, std::size_t times)
{
    std::string out;
    out.reserve(text.size() * times);
    for (std::size_t i = 0; i < times; ++i)
        out += text;
    return out;
}

std::vector<std::string> sorted(std::vector<std::string> items)
{
    std::sort(items.begin(), items.end());
    return items;
}
} // namespace tsubakit::general

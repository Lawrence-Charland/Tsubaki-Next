// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "test_utilities.hpp"

#include <openssl/evp.h>

#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

namespace tsubakit
{
void section(const std::string &title)
{
    std::cout << "\n" << title << std::endl;
}

std::string field(const std::string &text, const std::string &name)
{
    const std::string prefix = "# " + name + ":";
    for (const auto &line : split_lines(text))
    {
        if (line.rfind(prefix, 0) == 0)
            return trimmed(line.substr(prefix.size()));
    }
    return {};
}

std::vector<std::string> result_lines(const std::string &text,
                                      std::size_t width)
{
    std::vector<std::string> found;
    for (const auto &line : split_lines(text))
    {
        if (line.size() <= width || line[width] != ' ')
            continue;
        bool hex = true;
        for (std::size_t i = 0; i < width && hex; ++i)
            hex = (line[i] >= '0' && line[i] <= '9') ||
                  (line[i] >= 'a' && line[i] <= 'f');
        if (hex)
            found.push_back(line);
    }
    return found;
}

std::size_t count_results(const std::string &text, std::size_t width)
{
    return result_lines(text, width).size();
}

std::string digest(const std::filesystem::path &path, const std::string &algo)
{
    return digest_bytes(read_file(path), algo);
}

std::string digest_bytes(const std::string &bytes, const std::string &algo)
{
    const EVP_MD *md = EVP_get_digestbyname(algo.c_str());
    if (!md)
        return {};
    EVP_MD_CTX *ctx = EVP_MD_CTX_new();
    if (!ctx)
        return {};
    std::string hex;
    unsigned char result[EVP_MAX_MD_SIZE];
    unsigned int length = 0;
    if (EVP_DigestInit_ex(ctx, md, nullptr) == 1 &&
        EVP_DigestUpdate(ctx, bytes.data(), bytes.size()) == 1 &&
        EVP_DigestFinal_ex(ctx, result, &length) == 1)
    {
        static constexpr char digits[] = "0123456789abcdef";
        hex.reserve(length * 2u);
        for (unsigned int i = 0; i < length; ++i)
        {
            hex.push_back(digits[result[i] >> 4]);
            hex.push_back(digits[result[i] & 0x0f]);
        }
    }
    EVP_MD_CTX_free(ctx);
    return hex;
}

std::string read_file(const std::filesystem::path &path)
{
    std::ifstream in(path, std::ios::binary);
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

std::filesystem::path write(const std::filesystem::path &path,
                            const std::string &bytes)
{
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    return path;
}

std::string pstr(const std::filesystem::path &path)
{
    return path.generic_string();
}

std::vector<std::string> split_lines(const std::string &text)
{
    std::vector<std::string> lines;
    std::string current;
    for (const char c : text)
    {
        if (c == '\n')
        {
            lines.push_back(current);
            current.clear();
        }
        else
        {
            current.push_back(c);
        }
    }
    if (!current.empty())
        lines.push_back(current);
    return lines;
}

std::vector<std::string> split_ws(const std::string &text)
{
    std::vector<std::string> parts;
    std::string current;
    for (const char c : text)
    {
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' ||
            c == '\v')
        {
            if (!current.empty())
            {
                parts.push_back(current);
                current.clear();
            }
        }
        else
        {
            current.push_back(c);
        }
    }
    if (!current.empty())
        parts.push_back(current);
    return parts;
}

std::vector<std::string> split(const std::string &text, char sep)
{
    std::vector<std::string> parts;
    std::string current;
    for (const char c : text)
    {
        if (c == sep)
        {
            parts.push_back(current);
            current.clear();
        }
        else
        {
            current.push_back(c);
        }
    }
    parts.push_back(current);
    return parts;
}

std::string join(const std::vector<std::string> &parts, const char *sep)
{
    std::string out;
    for (std::size_t i = 0; i < parts.size(); ++i)
    {
        if (i != 0)
            out += sep;
        out += parts[i];
    }
    return out;
}

bool contains(const std::string &haystack, const std::string &needle)
{
    return haystack.find(needle) != std::string::npos;
}

bool starts_with(const std::string &text, const std::string &prefix)
{
    return text.rfind(prefix, 0) == 0;
}

bool ends_with(const std::string &text, const std::string &suffix)
{
    return text.size() >= suffix.size() &&
           text.compare(text.size() - suffix.size(), suffix.size(), suffix) ==
               0;
}

std::string trimmed(const std::string &text)
{
    const auto first = text.find_first_not_of(" \t\r\n\f\v");
    if (first == std::string::npos)
        return {};
    const auto last = text.find_last_not_of(" \t\r\n\f\v");
    return text.substr(first, last - first + 1);
}
} // namespace tsubakit

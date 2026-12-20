// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#ifndef LCPROJECTS_TSUBAKI_UTILITIES_HPP
#define LCPROJECTS_TSUBAKI_UTILITIES_HPP

#include "inquiries.hpp"

#include <cstddef>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <optional>
#include <ostream>
#include <string>
#include <system_error>
#include <unistd.h>
#include <unordered_map>
#include <utility>
#include <vector>

#if TSUBAKI_HAS_SYNCSTREAM == 0
#include <mutex>
#include <sstream>
#else
#include <syncstream>
#endif

// The key column of the report block, without the leading "# ".
#define TSUBAKI_COMMENT_KEY_WIDTH 19

namespace tsubaki
{
#if TSUBAKI_HAS_SYNCSTREAM == 0
class tsubaki_osyncstream : public std::ostream
{
  private:
    // Only two streams for now, so no mapper is needed.
    inline static std::mutex global_mtx;

  public:
    std::ostringstream buffer;
    std::ostream &target;
    tsubaki_osyncstream(std::ostream &os);
    ~tsubaki_osyncstream();
};

using osyncstream = tsubaki_osyncstream;
#else
using osyncstream = std::osyncstream;
#endif

class checksum_result
{
  private:
    std::string sum;
    std::error_code err;

  public:
    checksum_result(const std::string &sum_) : sum(sum_)
    {
    }
    checksum_result(const std::error_code &err_) : err(err_)
    {
    }
    explicit operator bool() const
    {
        return !err;
    }
    const std::string &value() const
    {
        return sum;
    }
    const std::error_code &error() const
    {
        return err;
    }
};

struct error_entry
{
    std::error_code ec;
    std::string op;
    error_entry(const std::error_code &ec_, std::string op_)
        : ec(ec_), op(op_) {};
};

struct task_token
{
    std::filesystem::path p;
    std::string sum;

    task_token() = default;
    task_token(const std::filesystem::path &p_) : p(p_)
    {
    }
    task_token(const std::filesystem::path &p_, const std::string &sum_)
        : p(p_), sum(sum_)
    {
    }
};

std::pair<std::string, std::string>
get_equation(const std::string &target, char separator, bool trim = true);

void trim_str(std::string &target);

void quote_off(std::string &target);

std::string quote_if(const std::string &target);

template <typename T, typename LT, typename RT, typename LHEADT>
std::string auto_endl(const T &arr, size_t width, LT lseparator, RT rseparator,
                      LHEADT line_head)
{
    std::ostringstream oss;
    if (arr.empty())
        oss << '\n';
    else
    {
        oss << line_head;
        size_t base_len = oss.str().length();
        for (auto i : arr)
        {
            std::ostringstream tmposs;
            tmposs << i;
            if (oss.str().length() > base_len &&
                oss.str().length() + tmposs.str().length() - base_len >= width)
                oss << '\n'
                    << (&i == &arr.back() ? "" : line_head),
                    base_len = oss.str().length();
            oss << lseparator << i << rseparator;
        }
        if (oss.str().back() != '\n')
            oss << '\n';
    }
    return oss.str();
}

std::vector<std::string> get_env_arr(const std::string &env_name,
                                     char separator);

// The only two places UTF-8 text and filesystem paths are exchanged.
std::filesystem::path to_fs_path(const std::string &text);

std::string from_fs_path(const std::filesystem::path &p);

std::string shown_name(const std::string &name);

std::ostream &operator<<(std::ostream &os, const error_entry &ee);

bool is_checksum(const std::string &target);

std::optional<task_token> parse_line(const std::string &line);

void write_line(const std::string &sum, const std::filesystem::path &p,
                std::ostream &os);

std::optional<std::string> get_file_content(std::istream &is, bool text);

void get_comment_values(
    const std::filesystem::path &target,
    std::unordered_map<std::string, std::vector<std::string>> &mapper);

std::string to_hex(const unsigned char *data, size_t len);

size_t terminal_width(std::FILE *stream = stdout);

class fd_guard
{
  private:
    int fd_;

  public:
    explicit fd_guard(int fd) noexcept;
    ~fd_guard();

    fd_guard(const fd_guard &) = delete;
    fd_guard &operator=(const fd_guard &) = delete;

    int get() const noexcept;
};

int random_number(int a, int b);
} // namespace tsubaki

#endif

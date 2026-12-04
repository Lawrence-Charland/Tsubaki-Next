// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#ifndef LCPROJECTS_TSUBAKI_UTILITIES_HPP
#define LCPROJECTS_TSUBAKI_UTILITIES_HPP

#include "inquirements.hpp"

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
#include "exit_codes.hpp"

#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#else
#include <syncstream>
#endif

// The key column of the report block, without the leading "# ".
#define TSUBAKI_COMMENT_KEYW 19

namespace tsubaki
{
#if defined(_WIN32)
inline int write(int fd, const void *buf, size_t count)
{
    return ::_write(fd, buf, static_cast<unsigned int>(count));
}
#else
using ::write;
#endif

#if TSUBAKI_HAS_SYNCSTREAM == 0
inline constexpr const char *mpguard_fail =
    "tsubaki_oss_mapper_gurad assertion failed: size() != 0.";
inline constexpr const char *destruct_fail =
    "~tsubaki_osyncstream assertion failed: find->second.second != 0.";

class tsubaki_oss_mapper_guard
{
  public:
    std::map<std::ostream *, std::pair<std::unique_ptr<std::mutex>, unsigned>>
        mapper;
    // Defensive inspection
#if !defined(NDEBUG)
    ~tsubaki_oss_mapper_guard()
    {
        if (!mapper.empty())
        {
            tsubaki::write(2, mpguard_fail, strlen(mpguard_fail));
            _Exit(TSUBAKI_UNEXPECTED);
        }
    }
#endif
};

class tsubaki_osyncstream : public std::ostream
{
  private:
    inline static tsubaki_oss_mapper_guard mtx_mapper;
    inline static std::mutex global_mtx;

  public:
    std::ostringstream buffer;
    std::ostream *ptr;
    tsubaki_osyncstream(std::ostream &_os);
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
    checksum_result(const std::string &_sum) : sum(_sum)
    {
    }
    checksum_result(const std::error_code &_err) : err(_err)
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
    error_entry(const std::error_code &_ec, std::string _op)
        : ec(_ec), op(_op) {};
};

struct task_token
{
    std::filesystem::path p;
    std::string sum;

    task_token() = default;
    task_token(const std::filesystem::path &_p) : p(_p)
    {
    }
    task_token(const std::filesystem::path &_p, const std::string &_sum)
        : p(_p), sum(_sum)
    {
    }
};

std::pair<std::string, std::string>
get_equation(const std::string &target, char separator, bool trim = true);

void trim_str(std::string &target);

void quote_off(std::string &target);

std::string quote_if(const std::string &target);

std::vector<std::string> get_env_arr(const std::string &env_name,
                                     char separator);

// The only two places UTF-8 text and filesystem paths are exchanged.
std::filesystem::path to_fs_path(const std::string &text);

std::string from_fs_path(const std::filesystem::path &p);

std::string shown_name(const std::string &name);

inline std::ostream &operator<<(std::ostream &os, const error_entry &ee)
{
    os << "Value: " << ee.ec.value() << ", Message: " << ee.ec.message()
       << ", Operation: " << shown_name(ee.op);
    return os;
}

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
  public:
    explicit fd_guard(int fd) noexcept;
    ~fd_guard();

    fd_guard(const fd_guard &) = delete;
    fd_guard &operator=(const fd_guard &) = delete;

    int get() const noexcept;

  private:
    int fd_;
};
} // namespace tsubaki

#endif

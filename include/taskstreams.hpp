// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#ifndef LCPROJECTS_TSUBAKI_TASKSTREAMS_HPP
#define LCPROJECTS_TSUBAKI_TASKSTREAMS_HPP

#include "utilities.hpp"

#include <atomic>
#include <cstddef>
#include <filesystem>
#include <istream>
#include <memory>
#include <mutex>
#include <optional>
#include <ostream>
#include <queue>
#include <string>
#include <vector>

namespace tsubaki
{
class basic_taskstream
{
  protected:
    virtual std::optional<task_token> pop_raw() = 0;
    mutable std::mutex mutex_;
    std::vector<error_entry> errors;

  public:
#if defined(TSUBAKI_BETA)
    inline static bool print_error = true;
#else
    inline static bool print_error = false;
#endif
    void report_error(const error_entry &error);
    void report_error_nolock(const error_entry &error);
    virtual std::optional<task_token> pop();
    virtual std::vector<error_entry> take_errors();
    virtual ~basic_taskstream() = default;
};

class cached_taskstream : public basic_taskstream
{
  private:
    std::queue<std::filesystem::path> cache;

  protected:
    std::optional<task_token> pop_raw() override;

  public:
    cached_taskstream(const std::queue<std::filesystem::path> &files)
        : cache(files)
    {
    }
    cached_taskstream() = default;
    void push(const std::filesystem::path &new_file);
    using basic_taskstream::pop;
};

class dirscanner : public basic_taskstream
{
  private:
    std::filesystem::recursive_directory_iterator it;
    std::vector<std::filesystem::path> excludes;
    bool find_excludes();
    void skip_if_possible();
    bool finished() const;

  protected:
    std::optional<task_token> pop_raw() override;

  public:
    dirscanner(const std::filesystem::path &dir,
               const std::vector<std::filesystem::path> &excludes_,
               bool follow_symlink = false);
    std::optional<task_token> pop() override;
};

class fanin_taskstream : public basic_taskstream
{
  private:
    std::vector<std::unique_ptr<basic_taskstream>> streams;
    std::atomic<size_t> cursor{0};

  protected:
    std::optional<task_token> pop_raw() override;

  public:
    void add_task(std::unique_ptr<basic_taskstream> task);
    std::vector<error_entry> take_errors() override;
    std::optional<task_token> pop() override;
};

class listscanner : public basic_taskstream
{
  private:
    std::istream &is;
    std::ostream &os;
    std::string pretty_name;
    bool rescan;
    bool trust;
    bool ended = false;

  protected:
    std::optional<task_token> pop_raw() override;

  public:
    listscanner(const std::string &name_, std::istream &is_, std::ostream &os_,
                bool rescan_, bool trust_)
        : is(is_), os(os_), pretty_name(name_), rescan(rescan_), trust(trust_)
    {
    }

    std::optional<task_token> pop() override;
};

class token_pool : public basic_taskstream
{
  private:
    std::queue<task_token> tokens;

  protected:
    std::optional<task_token> pop_raw() override;

  public:
    token_pool(const std::queue<task_token> &tokens_) : tokens(tokens_)
    {
    }

    std::optional<task_token> pop() override;
};
} // namespace tsubaki

#endif

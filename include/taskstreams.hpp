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
    // pop_lockfree is not necessarily lock-free, but pop_lockbased is always
    // lock-based.
    virtual std::optional<task_token> pop_lockfree() = 0;
    virtual std::optional<task_token> pop_lockbased();
    mutable std::mutex mutex_;
    std::vector<error_entry> errors;

  public:
#if defined(TSUBAKI_BETA)
    inline static bool print_error = true;
#else
    inline static bool print_error = false;
#endif
    inline static bool trust = false;

    void report_error_lockbased(const error_entry &error);
    void report_error_lockfree(const error_entry &error);
    virtual std::optional<task_token> pop();
    virtual std::vector<error_entry> take_errors();
    virtual ~basic_taskstream() = default;
};

class cached_taskstream : public basic_taskstream
{
  private:
    std::queue<std::filesystem::path> cache;

  protected:
    std::optional<task_token> pop_lockfree() override;

  public:
    cached_taskstream(const std::queue<std::filesystem::path> &files)
        : cache(files)
    {
    }
    cached_taskstream() = default;
    void push(const std::filesystem::path &new_file);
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
    std::optional<task_token> pop_lockfree() override;
    std::optional<task_token> pop_lockbased() override;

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
    std::optional<task_token> pop_lockfree() override;
    std::optional<task_token> pop_lockbased() override;

  public:
    void add_task(std::unique_ptr<basic_taskstream> task);
    std::vector<error_entry> take_errors() override;
};

class listscanner : public basic_taskstream
{
  private:
    std::istream &is;
    std::ostream &os;
    std::string pretty_name;
    bool rescan;
    bool ended = false;

  protected:
    std::optional<task_token> pop_lockfree() override;

  public:
    listscanner(const std::string &name_, std::istream &is_, std::ostream &os_,
                bool rescan_)
        : is(is_), os(os_), pretty_name(name_), rescan(rescan_)
    {
    }
};

class token_pool : public basic_taskstream
{
  private:
    std::queue<task_token> tokens;

  protected:
    std::optional<task_token> pop_lockfree() override;

  public:
    token_pool(const std::queue<task_token> &tokens_) : tokens(tokens_)
    {
    }
};
} // namespace tsubaki

#endif

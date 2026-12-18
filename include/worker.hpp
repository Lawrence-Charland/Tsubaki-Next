// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#ifndef LCPROJECTS_TSUBAKI_WORKER_HPP
#define LCPROJECTS_TSUBAKI_WORKER_HPP

#include "basic_taskstream.hpp"
#include "checksum_api.hpp"

#include <atomic>
#include <mutex>
#include <ostream>
#include <string>
#include <thread>
#include <vector>

namespace tsubaki
{
struct work_result
{
    std::string algorithm_name;
    bool verify = false;
    std::vector<error_entry> errors;
    std::vector<task_token> changed;
    std::vector<task_token> unsure;

    unsigned success = 0;
    unsigned failed = 0;
    unsigned unprocessed = 0;
    bool interrupted = false;
    double duration = 0;

    void print(std::ostream &os, bool in_details = true);
};

class work_manager
{
  private:
    std::ostream &os;
    std::ostream &ls;
    basic_taskstream &tasks;
    std::vector<std::thread> workers;
    std::thread progress;
    const checksum_api &api;
    std::atomic<bool> interrupted = false;
    std::atomic<bool> stop_printer = false;
    std::atomic<unsigned> success = 0;
    std::atomic<unsigned> failed = 0;
    std::atomic<unsigned> unprocessed = 0;
    std::string rend_str;
    work_result result;

    bool verbose;
    bool catch_sigint;
    void worker(bool verify, bool rend);
    void printer();
    void wait();
    mutable std::mutex mutex_;

  public:
    work_manager(basic_taskstream &tasks_, std::ostream &os_, std::ostream &ls_,
                 const checksum_api &api_, bool verify_, bool verbose_,
                 bool catch_sigint_)
        : os(os_), ls(ls_), tasks(tasks_), api(api_), verbose(verbose_),
          catch_sigint(catch_sigint_)
    {
        result.verify = verify_;
    }
    work_manager() = delete;
    work_manager(const work_manager &) = delete;
    work_manager &operator=(const work_manager &) = delete;
    work_result run(unsigned thread_count);
};

} // namespace tsubaki

#endif

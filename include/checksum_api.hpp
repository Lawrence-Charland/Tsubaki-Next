// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#ifndef LCPROJECTS_TSUBAKI_CHECKSUM_API_HPP
#define LCPROJECTS_TSUBAKI_CHECKSUM_API_HPP

#include "argparser.hpp"
#include "checksum.hpp"
#include "dpframework.hpp"

#include <atomic>
#include <filesystem>
#include <optional>
#include <ostream>
#include <string>

namespace tsubaki
{
// Why a checksum_api is unusable; none once it is ready to hash.
enum class checksum_error
{
    none,
    unknown_algorithm,
    missing_key,
    invalid_key,
};

class checksum_api
{
  private:
    algorithm algo = algorithm::none;
    std::string display_algo_name;
    std::string key;
    checksum_error err = checksum_error::none;
    provider pro = dpf_instance::ins().not_found;

  public:
    checksum_api() = default;
    checksum_api(const checksum_api &) = delete;
    checksum_api &operator=(const checksum_api &) = delete;

    bool ok() const;
    checksum_error error() const;
    bool hashing() const;
    bool keyed() const;
    const std::string &name() const;
    bool set_algo(const std::string &name);
    bool set_key(std::string _key);
    std::optional<std::string> check_args(argparser::ap_instance &cmdline,
                                          std::ostream &os);

    checksum_result calc(const std::filesystem::path &target,
                         std::atomic<bool> *signal = nullptr) const;
};
} // namespace tsubaki

#endif

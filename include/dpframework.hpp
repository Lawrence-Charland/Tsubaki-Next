// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#ifndef LCPROJECTS_TSUBAKI_DPFRAMEWORK_HPP
#define LCPROJECTS_TSUBAKI_DPFRAMEWORK_HPP

#include "dpheader.hpp"
#include "utilities.hpp"

#include <cstddef>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

#define TSUBAKI_PROVIDERS_ENV_NAME "TSUBAKI_DYNAMIC_PROVIDER_PATHS"

#define TSUBAKI_SYMBOL_ABI_VERSION "tsubaki_abi_version"
#define TSUBAKI_SYMBOL_NAME "tsubaki_provider_name"
#define TSUBAKI_SYMBOL_ALGO_INFO "tsubaki_algo_info"
#define TSUBAKI_SYMBOL_IS_KEYED "tsubaki_is_keyed"
#define TSUBAKI_SYMBOL_CHECK_KEY "tsubaki_check_key"
#define TSUBAKI_SYMBOL_IMPLEMENT "tsubaki_checksum_file"
#define TSUBAKI_SYMBOL_NEED_ARGS "tsubaki_need_more_args"
#define TSUBAKI_SYMBOL_ARGDEF "tsubaki_arg_definition"
#define TSUBAKI_SYMBOL_TAKE_ARGS "tsubaki_take_args"

namespace tsubaki
{
enum class provider_msg
{
    unknown,
    not_a_provider,
    dlsym_fail,
    bad_version,
    refused,
    success,
};

struct provider_sym
{
    int abi_version = 0;
    const char *name = nullptr;
    const char *algo_info = "No information provided.";
    bool is_keyed = false;
    bool (*check_key)(const char *, size_t) = nullptr;
    tsubaki_checksum_result (*implement)(const char *, const char *,
                                         size_t) = nullptr;
    bool need_args = false;
    const char *arg_def = nullptr;
    const char *(*take_args)(tsubaki_pass_content *, size_t) = nullptr;
};

struct provider
{
    provider_msg error = provider_msg::unknown;
    std::filesystem::path display_path;

    void *handle = nullptr;
    provider_sym sym;

    provider(const std::filesystem::path &path);
    provider() = default;
    provider(const provider &) = delete;
    provider &operator=(const provider &) = delete;
    provider(provider &&other) noexcept;
    provider &operator=(provider &&other) noexcept;

    ~provider();
};

class dpf_instance // [D]ynamic [P]rovider [F]ramework
{
  private:
    std::vector<std::string> search_paths;
    std::unordered_map<std::string, provider> provider_mapper;
    std::vector<error_entry> errors;
    dpf_instance();

  public:
    inline static bool allow = true;
    inline static const provider not_found;

    inline static dpf_instance &ins()
    {
        static dpf_instance result;
        return result;
    }

    dpf_instance(const dpf_instance &) = delete;
    dpf_instance(dpf_instance &&) = delete;
    dpf_instance &operator=(const dpf_instance &) = delete;

    const provider &find_provider(const std::string &key) const;
    void add_provider(const std::filesystem::path &pro_path,
                      bool manual = false);
    const std::vector<error_entry> &show_errors() const
    {
        return errors;
    }
    const std::unordered_map<std::string, provider> &show_mapper() const
    {
        return provider_mapper;
    }
    const std::vector<std::string> &show_paths() const
    {
        return search_paths;
    }
};

void dpf_instantiate(std::ostream &es, const std::vector<std::string> &extras);
} // namespace tsubaki

#endif

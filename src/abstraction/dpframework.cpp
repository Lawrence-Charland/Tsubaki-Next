// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "dpframework.hpp"
#include "checksum.hpp"
#include "taskstreams.hpp"
#include "utilities.hpp"

#include <exception>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string>
#include <system_error>
#include <utility>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <algorithm>
#include <cctype>
#include <windows.h>
#else
#include <dlfcn.h>
#endif

#if defined(TSUBAKI_BETA)
#include "logger.hpp"
#include <sstream>
#endif

namespace tsubaki
{
namespace
{
#if defined(_WIN32)
constexpr const char *provider_extension = ".dll";
constexpr char search_path_separator = ';';

void *find_symbol(void *module, const char *name)
{
    return reinterpret_cast<void *>(
        GetProcAddress(static_cast<HMODULE>(module), name));
}
void close_lib(void *handle)
{
    if (handle != nullptr)
        FreeLibrary(static_cast<HMODULE>(handle));
}
#else
constexpr const char *provider_extension = ".so";
constexpr char search_path_separator = ':';

void *find_symbol(void *module, const char *name)
{
    dlerror();
    void *found = dlsym(module, name);
    return dlerror() ? nullptr : found;
}
void close_lib(void *handle)
{
    if (handle != nullptr)
        dlclose(handle);
}
#endif

// Windows filesystems are case insensitive; elsewhere the match stays exact.
bool has_provider_extension(const std::filesystem::path &p)
{
#if defined(_WIN32)
    std::string extension = from_fs_path(p.extension());
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    return extension == provider_extension;
#else
    return p.extension() == provider_extension;
#endif
}
} // namespace

provider::provider(const std::filesystem::path &path) : display_path(path)
{
#if defined(_WIN32)
    handle = LoadLibraryW(display_path.wstring().c_str());
#else
    handle = dlopen(display_path.c_str(), RTLD_NOW | RTLD_LOCAL);
#endif
    if (!handle)
    {
        error = provider_msg::not_a_provider;
        return;
    }
    void *name_symbol = find_symbol(handle, TSUBAKI_SYMBOL_NAME);
    if (!name_symbol)
    { // missing name means not a provider, should free.
        error = provider_msg::not_a_provider;
        return;
    }
    const int *version = reinterpret_cast<const int *>(
        find_symbol(handle, TSUBAKI_SYMBOL_ABI_VERSION));
    if (!version)
    { // A module from before 3.0 has functions instead of constants and no
      // version symbol. Refusing it here keeps it from being read as data.
        error = provider_msg::dlsym_fail;
        return;
    }
    sym.abi_version = *version;
    if (sym.abi_version != TSUBAKI_ABI_VERSION)
    { // Incorrect verison
        error = provider_msg::bad_version;
        return;
    }
    sym.name = *reinterpret_cast<const char *const *>(name_symbol);
    if (!sym.name)
    {
        error = provider_msg::not_a_provider;
        return;
    }
    if (str_to_alg(sym.name) != algorithm::error)
    { // shadowing a built-in name is unacceptable
        error = provider_msg::refused;
        return;
    }
    if (void *info_symbol = find_symbol(handle, TSUBAKI_SYMBOL_ALGO_INFO))
        sym.algo_info = *reinterpret_cast<const char *const *>(info_symbol);
    if (void *keyed_symbol = find_symbol(handle, TSUBAKI_SYMBOL_IS_KEYED))
        sym.is_keyed = *reinterpret_cast<const bool *>(keyed_symbol);
    if (sym.is_keyed)
    {
        sym.check_key = reinterpret_cast<decltype(sym.check_key)>(
            find_symbol(handle, TSUBAKI_SYMBOL_CHECK_KEY));
        if (!sym.check_key)
        { // missing ckecker is unacceptable
            error = provider_msg::dlsym_fail;
            return;
        }
    }
    sym.implement = reinterpret_cast<decltype(sym.implement)>(
        find_symbol(handle, TSUBAKI_SYMBOL_IMPLEMENT));
    if (!sym.implement)
    { // no implement
        error = provider_msg::dlsym_fail;
        return;
    }
    void *need_args_symbol = find_symbol(handle, TSUBAKI_SYMBOL_NEED_ARGS);
    if (!need_args_symbol ||
        *reinterpret_cast<const bool *>(need_args_symbol) == false)
    {
        error = provider_msg::success;
        return;
    }
    sym.need_args = true;
    void *arg_def_symbol = find_symbol(handle, TSUBAKI_SYMBOL_ARGDEF);
    if (!arg_def_symbol)
    {
        error = provider_msg::dlsym_fail;
        return;
    }
    sym.arg_def = *reinterpret_cast<const char *const *>(arg_def_symbol);
    sym.take_args = reinterpret_cast<decltype(sym.take_args)>(
        find_symbol(handle, TSUBAKI_SYMBOL_TAKE_ARGS));
    if (!sym.take_args)
    {
        error = provider_msg::dlsym_fail;
        return;
    }
    error = provider_msg::success;
}

provider::provider(provider &&other) noexcept
    : error(other.error), display_path(std::move(other.display_path)),
      handle(other.handle), sym(other.sym)
{
    other.handle = nullptr;
}

provider &provider::operator=(provider &&other) noexcept
{
    if (this != &other)
    {
        close_lib(handle);
        error = other.error;
        display_path = std::move(other.display_path);
        handle = other.handle;
        sym = other.sym;
        other.handle = nullptr;
    }
    return *this;
}

provider::~provider()
{
    close_lib(handle);
}

dpf_instance::dpf_instance()
{
    if (!allow)
        return;
    search_paths =
        get_env_arr(TSUBAKI_PROVIDERS_ENV_NAME, search_path_separator);
    for (auto &path : search_paths)
    {
        bool prev_trust = basic_taskstream::trust;
        basic_taskstream::trust = true;
        try
        {
            dirscanner so_scanner(to_fs_path(path), {}, false);
            while (auto target = so_scanner.pop())
            {
                // Only provider modules can be loaded; the directory may
                // hold anything else.
                if (!has_provider_extension(target.value().p))
                    continue;
                add_provider(target.value().p);
            }
        }
        catch (const std::exception &e)
        {
            // a bad search path reaches here as std::invalid_argument.
            errors.emplace_back(
                std::make_error_code(std::errc::invalid_argument),
                "scanning provider directories: " + std::string(e.what()));
        }
        basic_taskstream::trust = prev_trust;
    }
}

const provider &dpf_instance::find_provider(const std::string &key) const
{
    auto find = provider_mapper.find(key);
    if (find == provider_mapper.end())
        return not_found;
    return find->second;
}

void dpf_instance::add_provider(const std::filesystem::path &pro_path,
                                bool manual)
{
    provider so_open(pro_path);
    if (so_open.error == provider_msg::success)
    {
        if (manual)
            provider_mapper[so_open.sym.name] = std::move(so_open);
        else
            provider_mapper.emplace(so_open.sym.name, std::move(so_open));
    }
    else
    {
        if (so_open.error == provider_msg::refused)
        {
            errors.emplace_back(std::make_error_code(std::errc::file_exists),
                                "loading \'" + from_fs_path(pro_path) +
                                    "\', which claims the built-in name \'" +
                                    so_open.sym.name + "\'");
        }
        else if (so_open.error == provider_msg::bad_version)
        {
            errors.emplace_back(
                std::make_error_code(std::errc::executable_format_error),
                "loading \'" + from_fs_path(pro_path) +
                    "\', which speaks ABI version " +
                    std::to_string(so_open.sym.abi_version) + ", not " +
                    std::to_string(TSUBAKI_ABI_VERSION));
        }
        else if (so_open.error == provider_msg::dlsym_fail)
        {
            errors.emplace_back(
                std::make_error_code(std::errc::executable_format_error),
                "loading \'" + from_fs_path(pro_path) +
                    "\', which does not export every required symbol");
        }
        else if (so_open.error == provider_msg::not_a_provider && manual)
        {
            errors.emplace_back(
                std::make_error_code(std::errc::executable_format_error),
                "opening \'" + from_fs_path(pro_path) + "\' as a provider");
        }
    }
}

void dpf_instantiate(std::ostream &es, const std::vector<std::string> &extras)
{
    static bool entered = false;
    if (entered)
        return;
    entered = true;
    try
    {
        for (auto extra : extras)
            dpf_instance::ins().add_provider(std::filesystem::path(extra),
                                             true);
        auto dpf_errors = dpf_instance::ins().show_errors();
        for (auto error : dpf_errors)
#if defined(TSUBAKI_BETA)
            logger::ins().write(log_level::error,
                                "DPF: " +
                                    ((std::ostringstream() << error).str()));
#else
            es << "DPF Error:  " << error << '\n';
#endif
    }
    catch (const std::exception &e)
    {
#if defined(TSUBAKI_BETA)
        logger::ins().write(log_level::error, std::string("DPF: ") + e.what());
#else
        es << "DPF Error:  what(): " << e.what() << '\n';
#endif
        dpf_instance::allow = false;
    }
}
} // namespace tsubaki
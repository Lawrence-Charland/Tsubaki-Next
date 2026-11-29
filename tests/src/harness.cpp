// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "harness.hpp"

#include <openssl/evp.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <fstream>
#include <iostream>
#include <sstream>
#include <thread>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#if defined(__APPLE__)
#include <mach-o/dyld.h>
#endif
#endif

namespace tests
{
namespace
{
constexpr const char *green = "\033[32m";
constexpr const char *red = "\033[31m";
constexpr const char *yellow = "\033[33m";
constexpr const char *cyan = "\033[36m";
constexpr const char *reset = "\033[0m";

std::string read_capture(const std::filesystem::path &path)
{
    std::ifstream in(path, std::ios::binary);
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

std::filesystem::path self_path(const char *argv0)
{
#if defined(_WIN32)
    std::wstring buffer(MAX_PATH, L'\0');
    for (;;)
    {
        const DWORD written = GetModuleFileNameW(
            nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (written == 0)
            return {};
        if (written < buffer.size())
        {
            buffer.resize(written);
            return std::filesystem::path(buffer);
        }
        buffer.resize(buffer.size() * 2);
    }
#elif defined(__linux__)
    std::string buffer(4096, '\0');
    const ssize_t written =
        ::readlink("/proc/self/exe", buffer.data(), buffer.size());
    if (written > 0)
    {
        buffer.resize(static_cast<std::size_t>(written));
        return std::filesystem::path(buffer);
    }
    return std::filesystem::canonical(argv0);
#elif defined(__APPLE__)
    uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    std::string buffer(size, '\0');
    _NSGetExecutablePath(buffer.data(), &size);
    return std::filesystem::weakly_canonical(std::filesystem::path(buffer));
#else
    return std::filesystem::canonical(argv0);
#endif
}

std::filesystem::path make_root()
{
#if defined(_WIN32)
    const unsigned long pid = GetCurrentProcessId();
#else
    const unsigned long pid = static_cast<unsigned long>(::getpid());
#endif
    char suffix[64]{};
    std::snprintf(suffix, sizeof suffix, "tsubaki-tests-%lu-%u", pid,
                  static_cast<unsigned>(
                      std::chrono::steady_clock::now().time_since_epoch().count() %
                      100000u));
    const auto root = std::filesystem::temp_directory_path() / suffix;
    std::filesystem::create_directories(root);
    return root;
}

#if defined(_WIN32)
std::wstring widen(const std::string &text)
{
    if (text.empty())
        return {};
    const int size = MultiByteToWideChar(CP_UTF8, 0, text.data(),
                                         static_cast<int>(text.size()),
                                         nullptr, 0);
    std::wstring wide(static_cast<std::size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
                        wide.data(), size);
    return wide;
}

std::string narrow(const std::wstring &text)
{
    if (text.empty())
        return {};
    const int size = WideCharToMultiByte(CP_UTF8, 0, text.data(),
                                         static_cast<int>(text.size()),
                                         nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
                        out.data(), size, nullptr, nullptr);
    return out;
}

std::wstring quote(const std::wstring &arg)
{
    std::wstring out = L"\"";
    std::size_t backslashes = 0;
    for (const wchar_t c : arg)
    {
        if (c == L'\\')
        {
            ++backslashes;
            continue;
        }
        out.append(backslashes, L'\\');
        if (c == L'"')
            out.push_back(L'\\');
        out.push_back(c);
        backslashes = 0;
    }
    out.append(backslashes * 2, L'\\');
    out.push_back(L'"');
    return out;
}

// The inherited environment with the overrides applied.
std::wstring environment_block(
    const std::vector<std::pair<std::string, std::string>> &overrides)
{
    std::vector<std::wstring> entries;
    if (wchar_t *block = GetEnvironmentStringsW())
    {
        for (const wchar_t *p = block; *p; p += std::wcslen(p) + 1)
            entries.emplace_back(p);
        FreeEnvironmentStringsW(block);
    }
    for (const auto &[name, value] : overrides)
    {
        const std::wstring prefix = widen(name) + L"=";
        entries.erase(std::remove_if(entries.begin(), entries.end(),
                                     [&](const std::wstring &entry) {
                                         return entry.rfind(prefix, 0) == 0;
                                     }),
                      entries.end());
        entries.push_back(prefix + widen(value));
    }
    std::wstring block;
    for (const auto &entry : entries)
    {
        block += entry;
        block.push_back(L'\0');
    }
    block.push_back(L'\0');
    return block;
}

HANDLE open_for_child(const std::filesystem::path &path, bool read)
{
    SECURITY_ATTRIBUTES inherit{};
    inherit.nLength = sizeof inherit;
    inherit.bInheritHandle = TRUE;
    return CreateFileW(path.wstring().c_str(),
                       read ? GENERIC_READ : GENERIC_WRITE,
                       FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit,
                       read ? OPEN_EXISTING : CREATE_ALWAYS,
                       FILE_ATTRIBUTE_NORMAL, nullptr);
}
#else
void close_fd(int fd)
{
    if (fd >= 0)
        ::close(fd);
}
#endif
} // namespace

Harness::Harness(const char *argv0)
    : self_(self_path(argv0)), root_(make_root())
{
}

Harness::~Harness()
{
    std::error_code ignored;
    std::filesystem::remove_all(root_, ignored);
}

Run Harness::run(const std::vector<std::string> &args, const Options &opts)
{
    std::vector<std::string> argv_text;
    argv_text.push_back(self_.string());
    argv_text.push_back("--run");
    argv_text.insert(argv_text.end(), args.begin(), args.end());
    return process(argv_text, opts);
}

Run Harness::process(const std::vector<std::string> &argv_text,
                     const Options &opts)
{
    const auto dir = root_ / ("run-" + std::to_string(++runs_));
    std::filesystem::create_directories(dir);
    const auto in_path = dir / "stdin";
    const auto out_path = dir / "stdout";
    const auto err_path = dir / "stderr";
    if (opts.stdin_data)
        write(in_path, *opts.stdin_data);

#if defined(_WIN32)
    const HANDLE in_handle =
        open_for_child(opts.stdin_data ? in_path : L"NUL", true);
    const HANDLE out_handle = open_for_child(out_path, false);
    const HANDLE err_handle = open_for_child(err_path, false);

    STARTUPINFOW startup{};
    startup.cb = sizeof startup;
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = in_handle;
    startup.hStdOutput = out_handle;
    startup.hStdError = err_handle;

    std::wstring command;
    for (const auto &arg : argv_text)
    {
        if (!command.empty())
            command.push_back(L' ');
        command += quote(widen(arg));
    }
    std::wstring command_buffer = command;
    const std::wstring block = environment_block(opts.env);

    PROCESS_INFORMATION process{};
    const BOOL started =
        CreateProcessW(nullptr, command_buffer.data(), nullptr, nullptr, TRUE,
                       CREATE_UNICODE_ENVIRONMENT,
                       const_cast<wchar_t *>(block.c_str()),
                       opts.cwd ? opts.cwd->wstring().c_str() : nullptr,
                       &startup, &process);
    CloseHandle(in_handle);
    CloseHandle(out_handle);
    CloseHandle(err_handle);

    Run result;
    if (!started)
    {
        result.rc = 127;
        result.err = "could not start the child process";
        return result;
    }
    const DWORD wait_ms =
        opts.timeout_ms > 0 ? static_cast<DWORD>(opts.timeout_ms) : INFINITE;
    const DWORD waited = WaitForSingleObject(process.hProcess, wait_ms);
    if (waited == WAIT_TIMEOUT)
    {
        TerminateProcess(process.hProcess, 124);
        WaitForSingleObject(process.hProcess, INFINITE);
        result.rc = 124;
    }
    else
    {
        DWORD code = 127;
        GetExitCodeProcess(process.hProcess, &code);
        result.rc = static_cast<int>(code);
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
#else
    const int in_fd = ::open(opts.stdin_data ? in_path.c_str() : "/dev/null",
                             O_RDONLY);
    const int out_fd =
        ::open(out_path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
    const int err_fd =
        ::open(err_path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);

    Run result;
    if (in_fd < 0 || out_fd < 0 || err_fd < 0)
    {
        close_fd(in_fd);
        close_fd(out_fd);
        close_fd(err_fd);
        result.rc = 127;
        result.err = "could not open the capture files";
        return result;
    }

    const pid_t pid = ::fork();
    if (pid == 0)
    {
        if (opts.cwd && ::chdir(opts.cwd->c_str()) != 0)
            ::_exit(127);
        for (const auto &[name, value] : opts.env)
            ::setenv(name.c_str(), value.c_str(), 1);
        ::dup2(in_fd, 0);
        ::dup2(out_fd, 1);
        ::dup2(err_fd, 2);
        close_fd(in_fd);
        close_fd(out_fd);
        close_fd(err_fd);
        std::vector<std::string> argv_copy = argv_text;
        std::vector<char *> argv_chars;
        for (auto &arg : argv_copy)
            argv_chars.push_back(arg.data());
        argv_chars.push_back(nullptr);
        ::execvp(argv_chars[0], argv_chars.data());
        ::_exit(127);
    }
    close_fd(in_fd);
    close_fd(out_fd);
    close_fd(err_fd);
    if (pid < 0)
    {
        result.rc = 127;
        result.err = "could not fork";
        return result;
    }

    int status = 0;
    bool timed_out = false;
    if (opts.timeout_ms <= 0)
        ::waitpid(pid, &status, 0);
    else
    {
        const auto deadline = std::chrono::steady_clock::now() +
                              std::chrono::milliseconds(opts.timeout_ms);
        for (;;)
        {
            const pid_t reaped = ::waitpid(pid, &status, WNOHANG);
            if (reaped != 0)
                break;
            if (std::chrono::steady_clock::now() >= deadline)
            {
                ::kill(pid, SIGKILL);
                ::waitpid(pid, &status, 0);
                timed_out = true;
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
    if (timed_out)
        result.rc = 124;
    else if (WIFEXITED(status))
        result.rc = WEXITSTATUS(status);
    else if (WIFSIGNALED(status))
        result.rc = 128 + WTERMSIG(status);
    else
        result.rc = 127;
#endif

    result.out = read_capture(out_path);
    result.err = read_capture(err_path);
    return result;
}

Run Harness::sum(const std::vector<std::string> &args, const Options &opts)
{
    std::vector<std::string> with_command{"sum"};
    with_command.insert(with_command.end(), args.begin(), args.end());
    return run(with_command, opts);
}

Run Harness::verify(const std::vector<std::string> &args, const Options &opts)
{
    std::vector<std::string> with_command{"verify"};
    with_command.insert(with_command.end(), args.begin(), args.end());
    return run(with_command, opts);
}

Run Harness::cmp(const std::vector<std::string> &args, const Options &opts)
{
    std::vector<std::string> with_command{"cmp"};
    with_command.insert(with_command.end(), args.begin(), args.end());
    return run(with_command, opts);
}

void Harness::ok(const std::string &id, const std::string &name)
{
    ++passed_;
    std::cout << "  " << green << "PASS" << reset << "  " << id << "  " << name
              << std::endl;
}

void Harness::bad(const std::string &id, const std::string &name,
                  const std::string &detail)
{
    ++failed_;
    failed_names_.push_back(id + " " + name);
    std::cout << "  " << red << "FAIL" << reset << "  " << id << "  " << name
              << std::endl;
    if (!detail.empty())
        std::cout << "        " << detail << std::endl;
}

void Harness::check(const std::string &id, const std::string &name,
                    bool passed, const std::string &detail)
{
    if (passed)
        ok(id, name);
    else
        bad(id, name, detail);
}

void Harness::skip(const std::string &id, const std::string &name,
                   const std::string &reason)
{
    ++skipped_;
    skipped_names_.push_back(id + " " + name + " (" + reason + ")");
    std::cout << "  " << cyan << "SKIP" << reset << "  " << id << "  " << name
              << "  (" << reason << ")" << std::endl;
}

void Harness::xpass(const std::string &id, const std::string &name)
{
    ++passed_;
    std::cout << "  " << green << "XPASS" << reset << " " << id << "  " << name
              << "  <- fixed; turn this into a regular case" << std::endl;
}

void Harness::xfail(const std::string &id, const std::string &name,
                    const std::string &detail)
{
    ++known_;
    known_names_.push_back(id + " " + name);
    std::cout << "  " << yellow << "XFAIL" << reset << " " << id << "  " << name
              << std::endl;
    if (!detail.empty())
        std::cout << "        " << detail << std::endl;
}

void Harness::regression(const std::string &id, const std::string &name,
                         int broken, const std::string &detail)
{
    if (broken == 0)
        xpass(id, name);
    else
        xfail(id, name, detail);
}

int Harness::report() const
{
    std::cout << "\n--------------------------------\n";
    std::cout << passed_ << " passed, " << failed_ << " failed, " << skipped_
              << " skipped, " << known_ << " known issues" << std::endl;
    if (!known_names_.empty())
    {
        std::cout << "known issues (do not affect the exit status):"
                  << std::endl;
        for (const auto &item : known_names_)
            std::cout << "  - " << item << std::endl;
    }
    if (!skipped_names_.empty())
    {
        std::cout << "skipped cases:" << std::endl;
        for (const auto &item : skipped_names_)
            std::cout << "  - " << item << std::endl;
    }
    if (!failed_names_.empty())
    {
        std::cout << "failed cases:" << std::endl;
        for (const auto &item : failed_names_)
            std::cout << "  - " << item << std::endl;
        return 1;
    }
    return 0;
}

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
    std::ifstream in(path, std::ios::binary);
    std::ostringstream text;
    text << in.rdbuf();
    return digest_bytes(text.str(), algo);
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
    return read_capture(path);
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
} // namespace tests

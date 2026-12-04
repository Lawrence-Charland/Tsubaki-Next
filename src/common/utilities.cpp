// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "utilities.hpp"
#include "checksum.hpp"
#include "inquirements.hpp"

#include <algorithm>
#include <fstream>
#include <ios>
#include <istream>
#include <iterator>
#include <string>
#include <unordered_map>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <io.h>
#include <windows.h>
#else
#include <sys/ioctl.h>
#include <unistd.h>
#endif
#include <utility>
#include <vector>

namespace tsubaki
{
#if TSUBAKI_HAS_SYNCSTREAM == 0
tsubaki_osyncstream::tsubaki_osyncstream(std::ostream &_os)
    : std::ostream(nullptr), ptr(&_os)
{
    rdbuf(buffer.rdbuf());
    clear();
    {
        std::lock_guard<std::mutex> lg(global_mtx);
        auto find = mtx_mapper.mapper.find(ptr);
        if (find == mtx_mapper.mapper.end())
            mtx_mapper.mapper.emplace(
                ptr, std::pair(std::make_unique<std::mutex>(), 1));
        else
            find->second.second++;
    }
}

tsubaki_osyncstream::~tsubaki_osyncstream()
{
    std::lock_guard<std::mutex> lg(global_mtx);
    auto find = mtx_mapper.mapper.find(ptr);
    {
        std::lock_guard<std::mutex> lg1(*(find->second.first));
        *ptr << buffer.str() << std::flush;
    }
    if (find->second.second == 1)
        mtx_mapper.mapper.erase(find);
    // Defensive inspection
#if !defined(NDEBUG)
    else if (find->second.second == 0)
    {
        tsubaki::write(2, destruct_fail, strlen(destruct_fail));
        _Exit(TSUBAKI_UNEXPECTED);
    }
#endif
    else
        find->second.second--;
}
#endif

std::pair<std::string, std::string> get_equation(const std::string &target,
                                                 char separator, bool trim)
{
    size_t pos = target.find(separator);
    if (pos == target.npos)
        return {target, ""};
    std::pair<std::string, std::string> result = {target.substr(0, pos),
                                                  target.substr(pos + 1)};
    if (trim)
        trim_str(result.first), trim_str(result.second);
    return result;
}

void trim_str(std::string &target)
{
    auto is_not_space = [](unsigned char c) { return !std::isspace(c); };
    target.erase(target.begin(),
                 std::find_if(target.begin(), target.end(), is_not_space));
    target.erase(
        std::find_if(target.rbegin(), target.rend(), is_not_space).base(),
        target.end());
}

void quote_off(std::string &target)
{
    if (target.length() <= 1)
        return;
    if ((target.front() == '\'' && target.back() == '\'') ||
        (target.front() == '\"' && target.back() == '\"'))
    {
        target = target.substr(1, target.length() - 2);
        quote_off(target);
    }
}

std::string quote_if(const std::string &target)
{
    if (target.length() > 1 &&
        ((target.front() == '\"' && target.back() == '\"') ||
         (target.front() == '\'' && target.back() == '\'')))
        return target;
    if (target.find(' ') != target.npos)
        return "\"" + target + "\"";
    return target;
}

// The program speaks UTF-8, Windows keeps paths as UTF-16. POSIX names are
// bytes, so they are not run through the UTF-8 constructor.
std::filesystem::path to_fs_path(const std::string &text)
{
#if defined(_WIN32) && !defined(__cpp_char8_t)
    return std::filesystem::u8path(text);
#elif defined(_WIN32)
    return std::filesystem::path(std::u8string(
        reinterpret_cast<const char8_t *>(text.data()), text.size()));
#else
    return std::filesystem::path(text);
#endif
}

std::string from_fs_path(const std::filesystem::path &p)
{
#if defined(_WIN32) && !defined(__cpp_char8_t)
    return p.generic_u8string();
#elif defined(_WIN32)
    const std::u8string text = p.generic_u8string();
    return std::string(reinterpret_cast<const char *>(text.data()),
                       text.size());
#else
    return p.string();
#endif
}

std::vector<std::string> get_env_arr(const std::string &env_name,
                                     char separator)
{
    std::vector<std::string> result;
#if defined(_WIN32)
    // Names here are literals, so a plain widening is enough.
    const std::wstring wide_name(env_name.begin(), env_name.end());
    const wchar_t *raw = _wgetenv(wide_name.c_str());
    const std::string value =
        raw ? from_fs_path(std::filesystem::path(raw)) : std::string();
#else
    const char *raw = std::getenv(env_name.c_str());
    const std::string value = raw ? raw : "";
#endif
    if (value.empty())
        return result;
    std::string::size_type start = 0;
    while (start <= value.size())
    {
        std::string::size_type pos = value.find(separator, start);
        if (pos == std::string::npos)
        {
            if (start < value.size())
                result.emplace_back(value, start);
            break;
        }
        if (pos > start)
            result.emplace_back(value, start, pos - start);
        start = pos + 1;
    }
    return result;
}

bool is_checksum(const std::string &target)
{
    // No width floor: a list line always starts with the checksum, so there is
    // nothing to tell it apart from a path.
    if (target.empty())
        return false;

    for (char c : target)
    {
        const bool ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') ||
                        (c >= 'A' && c <= 'F');
        if (!ok)
            return false;
    }
    return true;
}

namespace
{
// An escaped line starts with a backslash; inside, only \\, \n and \r are
// valid.
std::optional<std::string> unescape_name(const std::string &name)
{
    std::string out;
    out.reserve(name.size());
    for (size_t i = 0; i < name.size(); ++i)
    {
        if (name[i] != '\\')
        {
            out.push_back(name[i]);
            continue;
        }
        if (++i == name.size())
            return {};
        switch (name[i])
        {
        case '\\':
            out.push_back('\\');
            break;
        case 'n':
            out.push_back('\n');
            break;
        case 'r':
            out.push_back('\r');
            break;
        default:
            return {};
        }
    }
    return out;
}
} // namespace

std::optional<task_token> parse_line(const std::string &line)
{
    size_t i = line.find_first_not_of(" \t");
    if (i == std::string::npos)
        return {};

    bool escaped = false;
    if (line[i] == '\\')
    {
        escaped = true;
        ++i;
    }

    const size_t digest_begin = i;
    while (i < line.size() && line[i] != ' ' && line[i] != '\t')
        ++i;
    if (i == digest_begin || i == line.size())
        return {};

    const std::string digest(line, digest_begin, i - digest_begin);
    if (digest != none_checksum && !is_checksum(digest))
        return {};

    // One whitespace is consumed, then a space or '*' only when the path would
    // still be non-empty: that keeps the two-space and '*' forms apart from a
    // name that itself starts with a space or a star.
    ++i;
    if (line.size() - i > 1 && (line[i] == ' ' || line[i] == '*'))
        ++i;

    std::string path = line.substr(i);
    if (escaped)
    {
        std::optional<std::string> unescaped = unescape_name(path);
        if (!unescaped)
            return {};
        path = std::move(*unescaped);
    }

    if (digest == none_checksum)
        return task_token(to_fs_path(path));
    return task_token(to_fs_path(path), digest);
}

void write_line(const std::string &sum, const std::filesystem::path &p,
                std::ostream &os)
{
    const std::string name = from_fs_path(p);
    if (name.find_first_of("\n\r\\") != std::string::npos)
    {
        // Escaped: a leading backslash marks the line.
        os << '\\' << sum << "  ";
        for (char c : name)
        {
            switch (c)
            {
            case '\\':
                os << "\\\\";
                break;
            case '\n':
                os << "\\n";
                break;
            case '\r':
                os << "\\r";
                break;
            default:
                os << c;
                break;
            }
        }
    }
    else
        os << sum << "  " << name;
    os << '\n';
}

std::string shown_name(const std::string &name)
{
    // A line break would split the "#" comment and leave a bare path behind.
    std::string shown;
    shown.reserve(name.size());
    for (char c : name)
    {
        if (c == '\n')
            shown += "\\n";
        else if (c == '\r')
            shown += "\\r";
        else
            shown += c;
    }
    return shown;
}

std::optional<std::string> get_file_content(std::istream &is, bool text)
{
    std::string key;
    try
    {
        // Byte-for-byte by default: whatever is in the stream is the key.
        key.assign(std::istreambuf_iterator<char>(is),
                   std::istreambuf_iterator<char>());
    }
    catch (const std::ios_base::failure &)
    {
        return {};
    }
    if (is.bad() || (is.fail() && !is.eof()))
        return {};
    if (text)
    {
        // Text mode means the same thing as $(cat key): CRLF counts as a line
        // ending rather than as content, and so does whatever trails the last
        // line. A lone CR stays, because it is not a CRLF.
        std::string normalized;
        normalized.reserve(key.size());
        for (size_t i = 0; i < key.size(); ++i)
        {
            if (key[i] == '\r' && i + 1 < key.size() && key[i + 1] == '\n')
                continue;
            normalized.push_back(key[i]);
        }
        while (!normalized.empty() &&
               (normalized.back() == '\n' || normalized.back() == '\r'))
            normalized.pop_back();
        key = std::move(normalized);
    }
    if (key.empty())
        return {};
    return key;
}

// Appends values in file order; keys the caller did not pre-insert are
// ignored.
void get_comment_values(
    const std::filesystem::path &target,
    std::unordered_map<std::string, std::vector<std::string>> &mapper)
{
    if (mapper.empty())
        return;
    std::ifstream ifs(target);
    if (!ifs.good())
        return;
    std::string line;
    while (std::getline(ifs, line))
    {
        trim_str(line);
        if (line.empty() || line.at(0) != '#')
            continue;
        auto eq = get_equation(line.substr(1), ':');
        quote_off(eq.second);
        auto it = mapper.find(eq.first);
        if (it != mapper.end())
            it->second.push_back(std::move(eq.second));
    }
}

std::string to_hex(const unsigned char *data, size_t len)
{
    static constexpr char digits[] = "0123456789abcdef";
    std::string out;
    out.reserve(len * 2);
    for (size_t i = 0; i < len; ++i)
    {
        out.push_back(digits[data[i] >> 4]);
        out.push_back(digits[data[i] & 0x0f]);
    }
    return out;
}

size_t terminal_width(std::FILE *stream)
{
#if defined(_WIN32)
    // A redirected stream has no console buffer, and the call fails there.
    const auto handle =
        reinterpret_cast<HANDLE>(_get_osfhandle(_fileno(stream)));
    if (handle == INVALID_HANDLE_VALUE)
        return 0;
    CONSOLE_SCREEN_BUFFER_INFO info{};
    if (!GetConsoleScreenBufferInfo(handle, &info))
        return 0;
    const int width = info.srWindow.Right - info.srWindow.Left + 1;
    return width > 0 ? static_cast<size_t>(width) : 0;
#else
    winsize ws{};
    if (::ioctl(::fileno(stream), TIOCGWINSZ, &ws) != 0 || ws.ws_col == 0)
        return 0;
    return static_cast<size_t>(ws.ws_col);
#endif
}

fd_guard::fd_guard(int fd) noexcept : fd_(fd)
{
}

fd_guard::~fd_guard()
{
    if (fd_ >= 0)
    {
#if defined(_WIN32)
        _close(fd_);
#else
        ::close(fd_);
#endif
    }
}

int fd_guard::get() const noexcept
{
    return fd_;
}
} // namespace tsubaki
// The logic associated with GNU Coreutils line format was assisted by DeepSeek.

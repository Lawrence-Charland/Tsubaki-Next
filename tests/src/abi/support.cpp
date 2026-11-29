// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "abi.hpp"

#include <system_error>

namespace tests::abi
{
namespace
{
constexpr const char *head = R"(#include "dynamic_provider_header.hpp"

#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace tsubaki
{
extern "C"
{
)";

constexpr const char *tail = R"(}
}
)";
} // namespace

std::string block_name(const std::string &name)
{
    return "    const char *tsubaki_provider_name() noexcept { return \"" +
           name + "\"; }\n\n";
}

std::string block_is_keyed(bool value)
{
    return std::string("    bool tsubaki_is_keyed() noexcept { return ") +
           (value ? "true" : "false") + "; }\n\n";
}

std::string block_check_key(int length)
{
    return "    bool tsubaki_check_key(const char *, std::size_t n) noexcept\n"
           "    {\n        return n == " +
           std::to_string(length) + ";\n    }\n\n";
}

std::string block_algo_info(const std::string &text)
{
    return "    const char *tsubaki_algo_info() noexcept\n    {\n        "
           "return \"" +
           text + "\";\n    }\n\n";
}

std::string block_need_args(bool value)
{
    return std::string(
               "    bool tsubaki_need_more_args() noexcept { return ") +
           (value ? "true" : "false") + "; }\n\n";
}

std::string block_arg_def(const std::optional<std::string> &script)
{
    if (!script)
        return "    const char *tsubaki_arg_definition() noexcept"
               " { return nullptr; }\n\n";
    return "    const char *tsubaki_arg_definition() noexcept\n    {\n"
           "        return \"" +
           *script + "\";\n    }\n\n";
}

std::string block_take_args(const std::string &message)
{
    return "    const char *tsubaki_take_args(tsubaki_pass_content *,"
           " std::size_t) noexcept\n    {\n        return \"" +
           message + "\";\n    }\n\n";
}

std::string block_digest(const std::string &digest)
{
    return R"(    tsubaki_checksum_result tsubaki_checksum_file(const char *path,
                                                  const char *, std::size_t) noexcept
    {
        tsubaki_checksum_result r{};
        std::FILE *f = std::fopen(path, "rb");
        if (!f) { r.errcode = errno; return r; }
        std::fclose(f);
        std::snprintf(r.result, sizeof r.result, ")" +
           digest + R"(");
        return r;
    }
)";
}

std::string block_digest_key_length(const std::string &prefix)
{
    return R"(    tsubaki_checksum_result tsubaki_checksum_file(const char *path,
                                                  const char *, std::size_t len) noexcept
    {
        tsubaki_checksum_result r{};
        std::FILE *f = std::fopen(path, "rb");
        if (!f) { r.errcode = errno; return r; }
        std::fclose(f);
        std::snprintf(r.result, sizeof r.result, ")" +
           prefix + R"(%02x", (unsigned)len);
        return r;
    }
)";
}

std::string module(const std::string &name,
                   const std::vector<std::string> &blocks)
{
    std::string source = head;
    source += block_name(name);
    for (const auto &block : blocks)
        source += block;
    source += tail;
    return source;
}

std::string module_file(const std::string &name)
{
    return name + ext;
}

std::string dpf_error(std::errc code, const std::filesystem::path &module,
                      const std::string &why)
{
    const std::error_code ec = std::make_error_code(code);
    return "DPF Error: Value: " + std::to_string(ec.value()) +
           ", Message: " + ec.message() + ", Operation: loading \"" +
           tests::pstr(module) + "\", which " + why + "\n";
}

Builder::Builder(std::string compiler, std::filesystem::path outdir,
                 std::filesystem::path include)
    : compiler_(std::move(compiler)), outdir_(std::move(outdir)),
      include_(std::move(include))
{
    std::filesystem::create_directories(outdir_);
}

std::filesystem::path Builder::build(Harness &h, const std::string &filename,
                                     const std::string &source)
{
    const auto src = outdir_ / (filename + ".cpp");
    tests::write(src, source);
    const auto so = outdir_ / module_file(filename);
    std::vector<std::string> command{compiler_, "-std=c++23", "-fPIC",
                                     "-shared", "-O0", "-I",
                                     tests::pstr(include_), tests::pstr(src),
                                     "-o", tests::pstr(so)};
#if defined(_WIN32)
    // Without -static the module imports libstdc++-6.dll and fails to load
    // anywhere the runtime is not on the search path.
    command.insert(command.begin() + 5, "-static");
#endif
    auto r = h.process(command);
    if (r.rc != 0 && tests::contains(r.err, "latomic_asneeded"))
    {
        // Arch's arm-linux-gnueabihf spec appends -latomic_asneeded to every
        // link but ships no such library; the build script drops it the same
        // way, and a fixture has to be linkable with the compiler it names.
        command.insert(command.begin() + 5, "-fno-link-libatomic");
        r = h.process(command);
    }
    if (r.rc != 0)
        throw BuildError(filename + ": " + tests::trimmed(r.err));
    return so;
}

std::filesystem::path staging(const std::filesystem::path &root,
                              const std::string &label,
                              const std::vector<std::filesystem::path> &mods)
{
    const auto dir = root / "load" / label;
    std::filesystem::create_directories(dir);
    for (const auto &so : mods)
        std::filesystem::copy_file(
            so, dir / so.filename(),
            std::filesystem::copy_options::overwrite_existing);
    return dir;
}

std::vector<std::pair<std::string, std::string>>
env_for(const std::vector<std::filesystem::path> &dirs)
{
    std::string joined;
    for (const auto &dir : dirs)
    {
        if (!joined.empty())
            joined.push_back(path_separator);
        joined += tests::pstr(dir);
    }
    return {{"TSUBAKI_DYNAMIC_PROVIDER_PATHS", joined}};
}

std::optional<std::vector<std::string>> provider_row(const std::string &text,
                                                     const std::string &name)
{
    for (const auto &line : tests::split_lines(text))
    {
        const auto cells = tests::split_ws(line);
        if (cells.size() >= 4 && cells.front() == name)
        {
            std::vector<std::string> rest(cells.begin() + 3, cells.end());
            return std::vector<std::string>{cells[1], cells[2],
                                            tests::join(rest, " ")};
        }
    }
    return std::nullopt;
}

std::optional<int> loaded_count(const std::string &text)
{
    for (const auto &line : tests::split_lines(text))
    {
        if (!tests::starts_with(line, "(") ||
            !tests::contains(line, "dynamic algorithms loaded"))
            continue;
        const auto fields = tests::split_ws(line.substr(1));
        if (!fields.empty())
            return std::atoi(fields.front().c_str());
    }
    return std::nullopt;
}
} // namespace tests::abi

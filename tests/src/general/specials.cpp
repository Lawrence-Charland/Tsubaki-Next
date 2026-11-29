// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "harness.hpp"
#include "support.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <ostream>
#include <sstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#if !defined(_WIN32)
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace tests::general
{
// ---------------------------------------------------------------- 20-21

void test_special_files(tests::Harness &h, const std::filesystem::path &root)
{
    tests::section("20-21 Special files");
    if (is_windows)
    {
        h.skip("20", "a walk yields regular files only", skip_reason("FIFOs"));
        h.skip("21", "an explicitly named FIFO is read as a stream",
               skip_reason("FIFOs"));
        return;
    }
#if !defined(_WIN32)
    const auto fx = root / "t20";
    tests::write(fx / "a.txt", "a\n");
    tests::write(fx / "sub" / "b.txt", "b\n");
    ::mkfifo((fx / "pipe").c_str(), 0600);
    std::filesystem::create_symlink("../pipe", fx / "sub" / "link-pipe");
    std::string name =
        "a walk yields regular files only: a FIFO and a link to it are "
        "skipped without blocking";
    Options slow;
    slow.timeout_ms = 10000;
    auto r = h.sum({"sha256", tests::pstr(fx)}, slow);
    h.check("20", name,
            r.rc == 0 && tests::count_results(r.out) == 2 &&
                tests::field(r.out, "Errors") == "0" &&
                !tests::contains(r.out, "pipe"),
            "rc=" + std::to_string(r.rc) + " (124 means it hung) lines=" +
                std::to_string(tests::count_results(r.out)));

    const auto fx21 = root / "t21";
    const auto fifo = fx21 / "pipe";
    std::filesystem::create_directories(fx21);
    ::mkfifo(fifo.c_str(), 0600);
    std::thread writer([fifo] {
        std::ofstream out(fifo, std::ios::binary);
        out << "hello\n";
    });
    name = "an explicitly named FIFO is still read as a stream: the result "
           "matches what was written";
    r = h.sum({"sha256", tests::pstr(fifo)}, slow);
    writer.join();
    const std::string want = tests::digest_bytes("hello\n") + "  " +
                             tests::pstr(fifo);
    const auto got = tests::result_lines(r.out);
    h.check("21", name,
            r.rc == 0 && got.size() == 1 && got.front() == want,
            "rc=" + std::to_string(r.rc) + " result=" +
                (got.empty() ? "" : got.front()) + " want=" + want);
#else
    (void)h;
    (void)root;
#endif
}
// ---------------------------------------------------------------- 40

void test_stdout_output(tests::Harness &h, const std::filesystem::path &root)
{
    tests::section("40 Output to stdout");
    const auto fx = root / "o";
    std::filesystem::create_directories(fx);
    const auto a = fx / "a.txt";
    tests::write(a, "hello\n");
    const auto text_digest = tests::digest_bytes("hello\n");

    const std::string name =
        "-o - writes to stdout instead of a file named -";
    Options in_fx;
    in_fx.cwd = fx;
    const auto r = h.sum({"sha256", tests::pstr(a), "-o", "-"}, in_fx);
    h.check("40", name,
            r.rc == 0 &&
                tests::contains(r.out,
                                text_digest + "  " + tests::pstr(a) + "\n") &&
                !std::filesystem::exists(fx / "-"),
            "rc=" + std::to_string(r.rc) + " out=" + r.out + " dash=" +
                (std::filesystem::exists(fx / "-") ? "yes" : "no"));
}
// ---------------------------------------------------------------- 65-66

void test_crlf(tests::Harness &h, const std::filesystem::path &root)
{
    tests::section("65-66 Windows line endings");
    const auto fx = root / "t65";
    const auto a = tests::write(fx / "a.txt", "hello\n");

    std::string name = "sum --crlf writes CRLF into the file named by -o";
    if (!is_windows)
        h.skip("65", name, "--crlf exists in the Windows build only");
    else
    {
        const auto crlf = root / "crlf.txt";
        const auto lf = root / "lf.txt";
        const auto r_crlf =
            h.sum({"sha256", tests::pstr(a), "-o", tests::pstr(crlf), "--crlf"});
        const auto r_lf = h.sum({"sha256", tests::pstr(a), "-o", tests::pstr(lf)});
        // Raw bytes: --crlf is about the bytes on disk, not about reading text.
        const std::string body = tests::read_file(crlf);
        const std::string plain = tests::read_file(lf);
        h.check("65", name,
                r_crlf.rc == 0 && r_lf.rc == 0 &&
                    count_of(body, "\r\n") == count_of(body, "\n") &&
                    count_of(body, "\n") > 0 &&
                    !tests::contains(plain, "\r"),
                "rc=" + std::to_string(r_crlf.rc) + "/" +
                    std::to_string(r_lf.rc));
    }

    name = "--crlf is not an option on platforms that do not have it";
    if (is_windows)
        h.skip("66", name, "the option exists in the Windows build");
    else
    {
        const auto r = h.sum({"sha256", tests::pstr(a), "--crlf"});
        h.check("66", name,
                r.rc == 1 &&
                    tests::contains(r.out, "determining the file type of --crlf"),
                "rc=" + std::to_string(r.rc));
    }
}
} // namespace tests::general

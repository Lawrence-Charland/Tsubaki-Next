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
// ---------------------------------------------------------------- 41-44

void test_use_algo(tests::Harness &h, const std::filesystem::path &root)
{
    tests::section("41-44 Verify -u");
    const auto fx = root / "u";
    const auto a = tests::write(fx / "a.txt", "hello\n");
    const auto b = tests::write(fx / "b.txt", "world\n");

    std::string name =
        "-u overrides a stale Algorithm header, and says so on stderr";
    const auto stale = root / "stale.txt";
    tests::write(stale, "# Algorithm:         sha512\n" + tests::digest(a) +
                            " " + tests::pstr(a) + "\n");
    const auto r_header = h.verify({tests::pstr(stale), "-o", "-"});
    auto r_forced = h.verify({tests::pstr(stale), "-u", "sha256", "-o", "-"});
    h.check("41", name,
            r_header.rc == 0 && tests::field(r_header.out, "Changed") == "1" &&
                r_forced.rc == 0 &&
                tests::field(r_forced.out, "Changed") == "0" &&
                tests::field(r_forced.out, "Unsure") == "0" &&
                tests::field(r_forced.out, "Algorithm") == "sha256" &&
                tests::contains(r_forced.err, "Forced to use algorithm sha256"),
            "rc: header=" + std::to_string(r_header.rc) + " forced=" +
                std::to_string(r_forced.rc) +
                " changed: header=" + tests::field(r_header.out, "Changed") +
                " forced=" + tests::field(r_forced.out, "Changed"));

    name = "a listing without an Algorithm header needs -u, which then "
           "verifies it";
    const auto headerless = root / "headerless.txt";
    tests::write(headerless, tests::digest(a) + " " + tests::pstr(a) + "\n" +
                                 tests::digest(b) + " " + tests::pstr(b) + "\n");
    const auto r_plain = h.verify({tests::pstr(headerless), "-o", "-"});
    r_forced = h.verify({tests::pstr(headerless), "-u", "sha256", "-o", "-"});
    h.check("42", name,
            r_plain.rc == 64 &&
                tests::contains(r_plain.err, "no \"Algorithm:\" header") &&
                r_forced.rc == 0 &&
                tests::field(r_forced.out, "Changed") == "0" &&
                tests::field(r_forced.out, "Unsure") == "0" &&
                tests::count_results(r_forced.out) == 2,
            "rc: plain=" + std::to_string(r_plain.rc) + " forced=" +
                std::to_string(r_forced.rc) +
                " changed=" + tests::field(r_forced.out, "Changed"));

    name = "an unknown -u name is a command-line error";
    const auto manifest = root / "u.txt";
    h.sum({"sha256", tests::pstr(a), tests::pstr(b), "-o",
           tests::pstr(manifest)});
    auto r = h.verify({tests::pstr(manifest), "-u", "bogus", "-o", "-"});
    h.check("43", name,
            r.rc == 64 && tests::contains(r.err, "invalid algorithm: \"bogus\""),
            "rc=" + std::to_string(r.rc) + " err=" + r.err);

    name = "-u none is accepted, hashes nothing, and leaves every path unsure";
    r = h.verify({tests::pstr(manifest), "-u", "none", "-o", "-"});
    const auto none_lines = lines_starting_with(r.out, "<NONE> ");
    h.check("44", name,
            r.rc == 0 && none_lines.size() == 2 &&
                tests::field(r.out, "Algorithm") == "none" &&
                tests::field(r.out, "Not hashed") == "2" &&
                tests::field(r.out, "Hashed") == "0" &&
                tests::field(r.out, "Changed") == "0" &&
                tests::field(r.out, "Unsure") == "2" &&
                tests::field(r.out, "Errors") == "0",
            "rc=" + std::to_string(r.rc) + " none_lines=" +
                std::to_string(none_lines.size()) + " not_hashed=" +
                tests::field(r.out, "Not hashed") +
                " unsure=" + tests::field(r.out, "Unsure"));
}

// ---------------------------------------------------------------- 45-48

void test_verify_streams(tests::Harness &h,
                         const std::filesystem::path &root)
{
    tests::section("45-48 Verify from a stream");
    const auto fx = root / "v45";
    const auto a = tests::write(fx / "a.txt", "hello\n");
    const std::string manifest_text =
        sha256_header + tests::digest(a) + " " + tests::pstr(a) + "\n";
    const std::string want = tests::digest(a) + "  " + tests::pstr(a);
    Options from_stdin;
    from_stdin.stdin_data = manifest_text;

    std::string name =
        "a \"-\" manifest needs -u, because its header cannot be prefetched";
    auto r = h.verify({"-"}, from_stdin);
    h.check("45", name,
            r.rc == 64 && tests::contains(r.err, "cannot prefetch") &&
                tests::contains(r.err, "-u"),
            "rc=" + std::to_string(r.rc) + " err=" + r.err);

    name = "a \"-\" manifest with -u is verified to stdout, writing no file";
    const auto cwd = fx / "cwd";
    std::filesystem::create_directories(cwd);
    Options in_cwd;
    in_cwd.stdin_data = manifest_text;
    in_cwd.cwd = cwd;
    r = h.verify({"-", "-u", "sha256"}, in_cwd);
    h.check("46", name,
            r.rc == 0 && tests::field(r.out, "Changed") == "0" &&
                tests::field(r.out, "Unsure") == "0" &&
                tests::contains(r.out, want) &&
                std::filesystem::is_empty(cwd),
            "rc=" + std::to_string(r.rc) +
                " changed=" + tests::field(r.out, "Changed"));

    name = "a directory is refused as a manifest, not read as one";
    r = h.verify({tests::pstr(fx)});
    h.check("47", name,
            r.rc == 66 &&
                tests::contains(r.err, "cannot read the input file"),
            "rc=" + std::to_string(r.rc) + " err=" + r.err);

    name = "a named pipe is read as a manifest instead of being refused";
    if (is_windows)
    {
        h.skip("48", name, skip_reason("FIFOs"));
        return;
    }
#if !defined(_WIN32)
    const auto fx48 = root / "v48";
    const auto fifo = fx48 / "pipe";
    std::filesystem::create_directories(fx48);
    ::mkfifo(fifo.c_str(), 0600);
    std::thread writer([fifo, manifest_text] {
        std::ofstream out(fifo, std::ios::binary);
        out << manifest_text;
    });
    Options slow;
    slow.timeout_ms = 10000;
    r = h.verify({tests::pstr(fifo), "-u", "sha256", "-o", "-"}, slow);
    writer.join();
    const auto got = tests::result_lines(r.out);
    h.check("48", name,
            r.rc == 0 && tests::field(r.out, "Changed") == "0" &&
                got.size() == 1 && got.front() == want,
            "rc=" + std::to_string(r.rc) + " (124 means it hung) result=" +
                (got.empty() ? "" : got.front()));
#endif
}
// ---------------------------------------------------------------- 49-52

void test_text_key(tests::Harness &h, const std::filesystem::path &root)
{
    tests::section("49-52 Read a key file as text");
    const auto fx = root / "t49";
    const auto a = tests::write(fx / "a.txt", "hello\n");
    const auto key_crlf = root / "key-text-crlf";
    tests::write(key_crlf, "a\r\nb\r\n");
    const auto key_lf = root / "key-text-lf";
    tests::write(key_lf, "a\nb\n");
    const auto want =
        tests::result_lines(h.sum({"hmac_sha256", tests::pstr(a), "-k", "a\nb"}).out);

    std::string name = "--text reads a key file the way $(cat key) would: CRLF "
                       "folds to LF and the trailing line ending goes";
    const auto one_line = tests::write(root / "key-text-one", "secret\r\n");
    const auto lone_cr = tests::write(root / "key-text-lone", "a\rb");
    const auto tail_mix = tests::write(root / "key-text-tail", "a\r\n\n\r");
    const auto r_plain =
        h.sum({"hmac_sha256", tests::pstr(a), "-K", tests::pstr(key_crlf)});
    const auto r_text = h.sum({"hmac_sha256", tests::pstr(a), "-K",
                               tests::pstr(key_crlf), "--text"});
    const auto r_lf = h.sum({"hmac_sha256", tests::pstr(a), "-K",
                             tests::pstr(key_lf), "--text"});
    const auto r_one = h.sum({"hmac_sha256", tests::pstr(a), "-K",
                              tests::pstr(one_line), "--text"});
    const auto r_one_ref =
        h.sum({"hmac_sha256", tests::pstr(a), "-k", "secret"});
    const auto r_lone = h.sum({"hmac_sha256", tests::pstr(a), "-K",
                               tests::pstr(lone_cr), "--text"});
    const auto r_lone_ref =
        h.sum({"hmac_sha256", tests::pstr(a), "-k", "a\rb"});
    const auto r_tail = h.sum({"hmac_sha256", tests::pstr(a), "-K",
                               tests::pstr(tail_mix), "--text"});
    const auto r_tail_ref = h.sum({"hmac_sha256", tests::pstr(a), "-k", "a"});
    h.check("49", name,
            !want.empty() && tests::result_lines(r_plain.out) != want &&
                tests::result_lines(r_text.out) == want &&
                tests::result_lines(r_lf.out) == want &&
                tests::result_lines(r_one.out) ==
                    tests::result_lines(r_one_ref.out) &&
                tests::result_lines(r_lone.out) ==
                    tests::result_lines(r_lone_ref.out) &&
                tests::result_lines(r_tail.out) ==
                    tests::result_lines(r_tail_ref.out),
            "plain=" + tests::join(tests::result_lines(r_plain.out), " | ") +
                " text=" + tests::join(tests::result_lines(r_text.out), " | ") +
                " lf=" + tests::join(tests::result_lines(r_lf.out), " | "));

    name = "the flag also reaches -K -, leaves a -k literal alone, and only "
           "warns on a plain digest";
    Options from_stdin;
    from_stdin.stdin_data = std::string("a\r\nb\r\n");
    const auto r_stdin =
        h.sum({"hmac_sha256", tests::pstr(a), "-K", "-", "--text"}, from_stdin);
    const auto r_literal =
        h.sum({"hmac_sha256", tests::pstr(a), "-k", "a\r\nb", "--text"});
    const auto r_plain_digest = h.sum({"sha256", tests::pstr(a), "--text"});
    h.check("50", name,
            tests::result_lines(r_stdin.out) == want && r_stdin.rc == 0 &&
                r_literal.rc == 0 &&
                tests::result_lines(r_literal.out) != want &&
                r_plain_digest.rc == 0 &&
                tests::result_lines(r_plain_digest.out) ==
                    std::vector<std::string>{tests::digest(a) + "  " +
                                             tests::pstr(a)} &&
                tests::contains(r_plain_digest.err, "doesn't need key"),
            "stdin=" + tests::join(tests::result_lines(r_stdin.out), " | ") +
                " literal=" +
                tests::join(tests::result_lines(r_literal.out), " | ") +
                " plain=" +
                tests::join(tests::result_lines(r_plain_digest.out), " | ") +
                " plain_err=" + tests::trimmed(r_plain_digest.err));

    name = "verify --text re-hashes with the folded key; without it the file "
           "reads as changed";
    const auto manifest = root / "text.txt";
    h.sum({"hmac_sha256", tests::pstr(a), "-K", tests::pstr(key_crlf), "--text",
           "-o", tests::pstr(manifest)});
    const auto r_flag = h.verify({tests::pstr(manifest), "-K",
                                  tests::pstr(key_crlf), "--text", "-o", "-"});
    const auto r_no_flag =
        h.verify({tests::pstr(manifest), "-K", tests::pstr(key_crlf), "-o", "-"});
    h.check("51", name,
            r_flag.rc == 0 && tests::field(r_flag.out, "Changed") == "0" &&
                tests::field(r_flag.out, "Errors") == "0" &&
                r_no_flag.rc == 0 &&
                tests::field(r_no_flag.out, "Changed") == "1",
            "rc: flag=" + std::to_string(r_flag.rc) + " plain=" +
                std::to_string(r_no_flag.rc) +
                " changed: flag=" + tests::field(r_flag.out, "Changed") +
                " plain=" + tests::field(r_no_flag.out, "Changed"));

    name = "a repeated --text exits 64, -T is the same flag, it never supplies "
           "a key itself, and --help lists it";
    const auto r_twice = h.sum(
        {"hmac_sha256", tests::pstr(a), "-k", "secret", "--text", "--text"});
    const auto r_short =
        h.sum({"hmac_sha256", tests::pstr(a), "-K", tests::pstr(key_crlf), "-T"});
    const auto r_no_key = h.sum({"hmac_sha256", tests::pstr(a), "--text"});
    const auto r_help = h.run({"--help"});
    h.check("52", name,
            r_twice.rc == 64 &&
                tests::contains(r_twice.err, "Too many repetitions") &&
                tests::result_lines(r_short.out) == want &&
                r_no_key.rc == 64 && tests::contains(r_no_key.err, "needs a key") &&
                tests::result_lines(r_no_key.out).empty() && r_help.rc == 0 &&
                tests::contains(r_help.out, "--text") &&
                tests::contains(r_help.out, "-T") &&
                !tests::contains(r_help.out, "--strip-crlf"),
            "rc: twice=" + std::to_string(r_twice.rc) + " nokey=" +
                std::to_string(r_no_key.rc) + " short=" +
                tests::join(tests::result_lines(r_short.out), " | ") +
                " help=" + std::to_string(r_help.rc));
}
} // namespace tests::general

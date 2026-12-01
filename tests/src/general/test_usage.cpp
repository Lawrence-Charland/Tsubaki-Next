// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "test_harness.hpp"
#include "test_support.hpp"
#include "test_utilities.hpp"

#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#if !defined(_WIN32)
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace tsubakit::general
{
// ------------------------------------------------ Verify -u

void test_use_algo(tsubakit::test_instance &test)
{
    const auto &root = test.root();
    test_label label("USEALGO");
    tsubakit::section("Verify -u");
    const auto fx = root / "u";
    const auto file_a = tsubakit::write(fx / "a.txt", "hello\n");
    const auto file_b = tsubakit::write(fx / "b.txt", "world\n");

    std::string name =
        "-u overrides a stale Algorithm header, and says so on stderr";
    const auto stale = root / "stale.txt";
    tsubakit::write(stale, "# Algorithm:         sha512\n" +
                               tsubakit::digest(file_a) + " " +
                               tsubakit::pstr(file_a) + "\n");
    const auto r_header = test.verify({stale, "-o", "-"});
    auto r_forced = test.verify({stale, "-u", "sha256", "-o", "-"});
    check(
        test, ++label, name,
        r_header.rc == 2 && tsubakit::field(r_header.out, "Changed") == "1" &&
            r_forced.rc == 0 &&
            tsubakit::field(r_forced.out, "Changed") == "0" &&
            tsubakit::field(r_forced.out, "Unsure") == "0" &&
            tsubakit::field(r_forced.out, "Algorithm") == "sha256" &&
            tsubakit::contains(r_forced.err, "Forced to use algorithm sha256"),
        "rc: header=" + std::to_string(r_header.rc) +
            " forced=" + std::to_string(r_forced.rc) +
            " changed: header=" + tsubakit::field(r_header.out, "Changed") +
            " forced=" + tsubakit::field(r_forced.out, "Changed"));

    name = "a listing without an Algorithm header needs -u, which then "
           "verifies it";
    const auto headerless = root / "headerless.txt";
    tsubakit::write(headerless, tsubakit::digest(file_a) + " " +
                                    tsubakit::pstr(file_a) + "\n" +
                                    tsubakit::digest(file_b) + " " +
                                    tsubakit::pstr(file_b) + "\n");
    const auto r_plain = test.verify({headerless, "-o", "-"});
    r_forced = test.verify({headerless, "-u", "sha256", "-o", "-"});
    check(test, ++label, name,
          r_plain.rc == 64 &&
              tsubakit::contains(r_plain.err, "no \"Algorithm:\" header") &&
              r_forced.rc == 0 &&
              tsubakit::field(r_forced.out, "Changed") == "0" &&
              tsubakit::field(r_forced.out, "Unsure") == "0" &&
              tsubakit::count_results(r_forced.out) == 2,
          "rc: plain=" + std::to_string(r_plain.rc) +
              " forced=" + std::to_string(r_forced.rc) +
              " changed=" + tsubakit::field(r_forced.out, "Changed"));

    name = "an unknown -u name is a command-line error";
    const auto manifest = root / "u.txt";
    test.sum({"sha256", file_a, file_b, "-o", manifest});
    auto result = test.verify({manifest, "-u", "bogus", "-o", "-"});
    check(test, ++label, name,
          result.rc == 64 &&
              tsubakit::contains(result.err, "invalid algorithm: \"bogus\""),
          result);

    name = "-u none is accepted, hashes nothing, and leaves every path unsure";
    result = test.verify({manifest, "-u", "none", "-o", "-"});
    const auto none_lines = lines_starting_with(result.out, "<NONE> ");
    check(test, ++label, name,
          result.rc == 2 && none_lines.size() == 2 &&
              tsubakit::field(result.out, "Algorithm") == "none" &&
              tsubakit::field(result.out, "Not hashed") == "2" &&
              tsubakit::field(result.out, "Hashed") == "0" &&
              tsubakit::field(result.out, "Changed") == "0" &&
              tsubakit::field(result.out, "Unsure") == "2" &&
              tsubakit::field(result.out, "Errors") == "0",
          result,
          " none_lines=" + std::to_string(none_lines.size()) +
              " not_hashed=" + tsubakit::field(result.out, "Not hashed") +
              " unsure=" + tsubakit::field(result.out, "Unsure"));
}

// ------------------------------------------------ Verify from a stream

void test_verify_streams(tsubakit::test_instance &test)
{
    const auto &root = test.root();
    test_label label("STREAM");
    tsubakit::section("Verify from a stream");
    const auto fx = root / "stream";
    const auto file_a = tsubakit::write(fx / "a.txt", "hello\n");
    const std::string manifest_text = sha256_header + tsubakit::digest(file_a) +
                                      " " + tsubakit::pstr(file_a) + "\n";
    const std::string want =
        tsubakit::digest(file_a) + "  " + tsubakit::pstr(file_a);
    run_options from_stdin;
    from_stdin.stdin_data = manifest_text;

    std::string name =
        "a \"-\" manifest needs -u, because its header cannot be prefetched";
    auto result = test.verify({"-"}, from_stdin);
    check(test, ++label, name,
          result.rc == 64 &&
              tsubakit::contains(result.err, "cannot prefetch") &&
              tsubakit::contains(result.err, "-u"),
          result);

    name = "a \"-\" manifest with -u is verified to stdout, writing no file";
    const auto cwd = fx / "cwd";
    std::filesystem::create_directories(cwd);
    run_options in_cwd;
    in_cwd.stdin_data = manifest_text;
    in_cwd.cwd = cwd;
    result = test.verify({"-", "-u", "sha256"}, in_cwd);
    check(test, ++label, name,
          result.rc == 0 && tsubakit::field(result.out, "Changed") == "0" &&
              tsubakit::field(result.out, "Unsure") == "0" &&
              tsubakit::contains(result.out, want) &&
              std::filesystem::is_empty(cwd),
          result, " changed=" + tsubakit::field(result.out, "Changed"));

    name = "a directory is refused as a manifest, not read as one";
    result = test.verify({fx});
    check(test, ++label, name,
          result.rc == 66 &&
              tsubakit::contains(result.err, "cannot read the input file"),
          result);

    name = "a named pipe is read as a manifest instead of being refused";
    if (is_windows)
    {
        skip(test, ++label, name, skip_reason("FIFOs"));
        return;
    }
#if !defined(_WIN32)
    const auto fx_fifo = root / "stream-fifo";
    const auto fifo = fx_fifo / "pipe";
    std::filesystem::create_directories(fx_fifo);
    ::mkfifo(fifo.c_str(), 0600);
    std::thread writer([fifo, manifest_text] {
        std::ofstream out(fifo, std::ios::binary);
        out << manifest_text;
    });
    run_options slow;
    slow.timeout_ms = 10000;
    result = test.verify({fifo, "-u", "sha256", "-o", "-"}, slow);
    writer.join();
    const auto got = tsubakit::result_lines(result.out);
    check(test, ++label, name,
          result.rc == 0 && tsubakit::field(result.out, "Changed") == "0" &&
              got.size() == 1 && got.front() == want,
          result,
          " (124 means it hung) result=" + (got.empty() ? "" : got.front()));
#endif
}
// ------------------------------------------------ Read a key file as text

void test_text_key(tsubakit::test_instance &test)
{
    const auto &root = test.root();
    test_label label("TEXTKEY");
    tsubakit::section("Read a key file as text");
    const auto fx = root / "text-key";
    const auto file_a = tsubakit::write(fx / "a.txt", "hello\n");
    const auto key_crlf = root / "key-text-crlf";
    tsubakit::write(key_crlf, "a\r\nb\r\n");
    const auto key_lf = root / "key-text-lf";
    tsubakit::write(key_lf, "a\nb\n");
    const auto want = tsubakit::result_lines(
        test.sum({"hmac_sha256", file_a, "-k", "a\nb"}).out);

    std::string name = "--text reads a key file the way $(cat key) would: CRLF "
                       "folds to LF and the trailing line ending goes";
    const auto one_line = tsubakit::write(root / "key-text-one", "secret\r\n");
    const auto lone_cr = tsubakit::write(root / "key-text-lone", "a\rb");
    const auto tail_mix = tsubakit::write(root / "key-text-tail", "a\r\n\n\r");
    const auto r_plain = test.sum({"hmac_sha256", file_a, "-K", key_crlf});
    const auto r_text =
        test.sum({"hmac_sha256", file_a, "-K", key_crlf, "--text"});
    const auto r_lf = test.sum({"hmac_sha256", file_a, "-K", key_lf, "--text"});
    const auto r_one =
        test.sum({"hmac_sha256", file_a, "-K", one_line, "--text"});
    const auto r_one_ref = test.sum({"hmac_sha256", file_a, "-k", "secret"});
    const auto r_lone =
        test.sum({"hmac_sha256", file_a, "-K", lone_cr, "--text"});
    const auto r_lone_ref = test.sum({"hmac_sha256", file_a, "-k", "a\rb"});
    const auto r_tail =
        test.sum({"hmac_sha256", file_a, "-K", tail_mix, "--text"});
    const auto r_tail_ref = test.sum({"hmac_sha256", file_a, "-k", "a"});
    check(
        test, ++label, name,
        !want.empty() && tsubakit::result_lines(r_plain.out) != want &&
            tsubakit::result_lines(r_text.out) == want &&
            tsubakit::result_lines(r_lf.out) == want &&
            tsubakit::result_lines(r_one.out) ==
                tsubakit::result_lines(r_one_ref.out) &&
            tsubakit::result_lines(r_lone.out) ==
                tsubakit::result_lines(r_lone_ref.out) &&
            tsubakit::result_lines(r_tail.out) ==
                tsubakit::result_lines(r_tail_ref.out),
        "plain=" + tsubakit::join(tsubakit::result_lines(r_plain.out), " | ") +
            " text=" +
            tsubakit::join(tsubakit::result_lines(r_text.out), " | ") +
            " lf=" + tsubakit::join(tsubakit::result_lines(r_lf.out), " | "));

    name = "the flag also reaches -K -, leaves a -k literal alone, and only "
           "warns on a plain digest";
    run_options from_stdin;
    from_stdin.stdin_data = std::string("a\r\nb\r\n");
    const auto r_stdin =
        test.sum({"hmac_sha256", file_a, "-K", "-", "--text"}, from_stdin);
    const auto r_literal =
        test.sum({"hmac_sha256", file_a, "-k", "a\r\nb", "--text"});
    const auto r_plain_digest = test.sum({"sha256", file_a, "--text"});
    check(
        test, ++label, name,
        tsubakit::result_lines(r_stdin.out) == want && r_stdin.rc == 0 &&
            r_literal.rc == 0 &&
            tsubakit::result_lines(r_literal.out) != want &&
            r_plain_digest.rc == 0 &&
            tsubakit::result_lines(r_plain_digest.out) ==
                std::vector<std::string>{tsubakit::digest(file_a) + "  " +
                                         tsubakit::pstr(file_a)} &&
            tsubakit::contains(r_plain_digest.err, "doesn't need key"),
        "stdin=" + tsubakit::join(tsubakit::result_lines(r_stdin.out), " | ") +
            " literal=" +
            tsubakit::join(tsubakit::result_lines(r_literal.out), " | ") +
            " plain=" +
            tsubakit::join(tsubakit::result_lines(r_plain_digest.out), " | ") +
            " plain_err=" + tsubakit::trimmed(r_plain_digest.err));

    name = "verify --text re-hashes with the folded key; without it the file "
           "reads as changed";
    const auto manifest = root / "text.txt";
    test.sum({"hmac_sha256", file_a, "-K", key_crlf, "--text", "-o", manifest});
    const auto r_flag =
        test.verify({manifest, "-K", key_crlf, "--text", "-o", "-"});
    const auto r_no_flag = test.verify({manifest, "-K", key_crlf, "-o", "-"});
    check(test, ++label, name,
          r_flag.rc == 0 && tsubakit::field(r_flag.out, "Changed") == "0" &&
              tsubakit::field(r_flag.out, "Errors") == "0" &&
              r_no_flag.rc == 2 &&
              tsubakit::field(r_no_flag.out, "Changed") == "1",
          "rc: flag=" + std::to_string(r_flag.rc) +
              " plain=" + std::to_string(r_no_flag.rc) +
              " changed: flag=" + tsubakit::field(r_flag.out, "Changed") +
              " plain=" + tsubakit::field(r_no_flag.out, "Changed"));

    name = "a repeated --text is accepted, -T is the same flag, it never "
           "supplies a key itself, and --help lists it";
    const auto r_twice =
        test.sum({"hmac_sha256", file_a, "-k", "secret", "--text", "--text"});
    const auto r_short =
        test.sum({"hmac_sha256", file_a, "-K", key_crlf, "-T"});
    const auto r_no_key = test.sum({"hmac_sha256", file_a, "--text"});
    const auto r_help = test.run({"--help"});
    check(test, ++label, name,
          r_twice.rc == 0 &&
              tsubakit::result_lines(r_twice.out) ==
                  tsubakit::result_lines(r_one_ref.out) &&
              tsubakit::result_lines(r_short.out) == want &&
              r_no_key.rc == 64 &&
              tsubakit::contains(r_no_key.err, "needs a key") &&
              tsubakit::result_lines(r_no_key.out).empty() && r_help.rc == 0 &&
              tsubakit::contains(r_help.out, "--text") &&
              tsubakit::contains(r_help.out, "-T") &&
              !tsubakit::contains(r_help.out, "--strip-crlf"),
          "rc: twice=" + std::to_string(r_twice.rc) +
              " nokey=" + std::to_string(r_no_key.rc) + " short=" +
              tsubakit::join(tsubakit::result_lines(r_short.out), " | ") +
              " help=" + std::to_string(r_help.rc));
}
} // namespace tsubakit::general

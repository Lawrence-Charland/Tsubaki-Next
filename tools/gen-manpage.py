#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
# Copyright (C) 2026 Lawrence Charland
"""Render the manual page from the English usage document.

The usage document is the only source: this script translates its layout into
roff and adds nothing.  It understands exactly the Markdown used there -
headings, paragraphs, bullet lists, fenced code, two-column tables, inline
code, emphasis and links - and drops the two parts that mean nothing on a
terminal:

* the H1 and the preamble above the first `##`, which a man page replaces with
  `.TH`;
* the `Contents` section, since `man` has no jumps.
"""

import argparse
import re
import sys
import textwrap
from pathlib import Path

DEFAULT_INPUT = Path(__file__).resolve().parent.parent / "docs" / "USAGE.md"

LINK = re.compile(r"\[([^\]]+)\]\(([^)\s]+)\)")
SEPARATOR = re.compile(r":?-{3,}:?")


def escape(text):
    out = []
    for ch in text:
        if ch == "\\":
            out.append("\\e")
        elif ch == "-":
            out.append("\\-")
        elif ch == "\u2014":
            out.append("\\(em")
        elif ch == "\u2013":
            out.append("\\(en")
        else:
            out.append(ch)
    return "".join(out)


def line(text):
    # A leading control character would be read as a request.
    return "\\&" + text if text[:1] in (".", "'") else text


def fill(text, width=78):
    # Filled text may break anywhere; escapes hold no spaces, so this is safe.
    return [line(part) for part in
            textwrap.wrap(text, width, break_long_words=False,
                          break_on_hyphens=False)]


def link(text, target):
    if target.startswith(("http://", "https://")):
        if text == target:
            return "\\fI" + escape(target) + "\\fP"
        return inline(text) + " (\\fI" + escape(target) + "\\fP)"
    if target.startswith("#"):
        return "\\fI" + inline(text) + "\\fP"
    # Another document in this repository: no way to reach it from `man`.
    return inline(text)


def inline(text):
    out = []
    i = 0
    n = len(text)
    while i < n:
        ch = text[i]
        if ch == "`":
            end = text.find("`", i + 1)
            if end > i:
                out.append("\\f(CR" + escape(text[i + 1:end]) + "\\fP")
                i = end + 1
                continue
        elif ch == "*" and text.startswith("**", i):
            end = text.find("**", i + 2)
            if end > i:
                out.append("\\fB" + inline(text[i + 2:end]) + "\\fP")
                i = end + 2
                continue
        elif ch == "_" and (i == 0 or not text[i - 1].isalnum()):
            end = text.find("_", i + 1)
            if end > i and (end + 1 == n or not text[end + 1].isalnum()):
                out.append("\\fI" + inline(text[i + 1:end]) + "\\fP")
                i = end + 1
                continue
        elif ch == "[":
            match = LINK.match(text, i)
            if match:
                out.append(link(match.group(1), match.group(2)))
                i = match.end()
                continue
        out.append(escape(ch))
        i += 1
    return "".join(out)


def is_break(text):
    return text.startswith(("- ", "## ", "### ", "# ", "```", "|"))


def blocks(lines):
    i = 0
    while i < len(lines):
        text = lines[i].strip()
        if not text:
            i += 1
        elif text.startswith("### "):
            yield "h3", text[4:]
            i += 1
        elif text.startswith("## "):
            yield "h2", text[3:]
            i += 1
        elif text.startswith("# "):
            yield "h1", text[2:]
            i += 1
        elif text.startswith("```"):
            i += 1
            body_lines = []
            while i < len(lines) and not lines[i].strip().startswith("```"):
                body_lines.append(lines[i])
                i += 1
            i += 1
            yield "code", body_lines
        elif text.startswith("|"):
            rows = []
            while i < len(lines) and lines[i].strip().startswith("|"):
                cells = lines[i].strip().strip("|").split("|")
                rows.append([cell.strip() for cell in cells])
                i += 1
            # The first row is the header, the second the `| --- |` rule.
            if len(rows) > 1 and all(SEPARATOR.fullmatch(c) for c in rows[1]):
                rows = rows[2:]
            yield "table", rows
        else:
            kind = "bullet" if text.startswith("- ") else "para"
            parts = [text[2:] if kind == "bullet" else text]
            i += 1
            while i < len(lines):
                cont = lines[i].strip()
                if kind == "bullet" and cont.startswith("- "):
                    break
                if not cont or is_break(cont):
                    break
                parts.append(cont)
                i += 1
            yield kind, " ".join(parts)


def body(lines):
    started = False
    skipping = False
    for kind, payload in blocks(lines):
        if kind == "h2":
            started = True
            skipping = payload.strip().lower() == "contents"
        if not started or skipping:
            continue
        yield kind, payload


def render(lines, version):
    out = [".TH TSUBAKI 1"]
    if version:
        out[-1] += ' "" "Tsubaki ' + escape(version) + '"'
    previous = None
    for kind, payload in body(lines):
        if kind == "h2":
            out.append('.SH "' + escape(payload.upper()) + '"')
        elif kind == "h3":
            out.append('.SS "' + escape(payload.upper()) + '"')
        elif kind == "para":
            if previous not in ("h2", "h3"):
                out.append(".PP")
            out.extend(fill(inline(payload)))
        elif kind == "bullet":
            out.append(".IP \\(bu 2")
            out.extend(fill(inline(payload)))
        elif kind == "code":
            if previous in ("para", "bullet"):
                out.append(".PP")
            out.append(".nf")
            out.append(".ft CR")
            out.extend(line(escape(raw)) for raw in payload)
            out.append(".ft P")
            out.append(".fi")
        elif kind == "table":
            for row in payload:
                out.append(".TP")
                out.extend(fill(inline(row[0])))
                out.extend(fill(inline(" ".join(c for c in row[1:] if c))))
        previous = kind
    return "\n".join(out) + "\n"


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--input", default=str(DEFAULT_INPUT),
                        help="Markdown usage document (default: docs/USAGE.md)")
    parser.add_argument("--output", default="-",
                        help="roff output file, `-` for stdout")
    parser.add_argument("--version", help="version shown in the header")
    args = parser.parse_args(argv)

    text = Path(args.input).read_text(encoding="utf-8")
    page = render(text.splitlines(), args.version)
    if args.output == "-":
        sys.stdout.write(page)
    else:
        Path(args.output).write_text(page, encoding="utf-8")
    return 0


if __name__ == "__main__":
    sys.exit(main())

# This script is partially assisted by DeepSeek.

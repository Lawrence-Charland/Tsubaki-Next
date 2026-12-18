#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
# Copyright (C) 2026 Lawrence Charland
"""Build and install Tsubaki-Next.

    tools/install.py              # install to /usr/local
    tools/install.py ./_stage     # install to another prefix

Picks the release preset for this machine -- linux-gcc-release or
macos-release -- fetches an empty ArgParser submodule, configures the
preset into build/<preset>, builds and only then asks whether to install.  Tests are left
out: the installed product does not need them, so their dependencies are not
fetched.  The build directory is kept, so a second run is incremental.

The only argument is the installation prefix.  There is deliberately no way
to pass CMake options or to pick a build type: the preset decides.
"""

import os
import platform
import re
import shutil
import subprocess
import sys
from pathlib import Path

SOURCE_DIR = Path(__file__).resolve().parent.parent
CMAKE_MINIMUM = (3, 21)
DEFAULT_PREFIX = Path("/usr/local")

GENERATOR_LINE = re.compile(r"^CMAKE_GENERATOR:INTERNAL=(.+)$", re.MULTILINE)


def fail(message):
    print(f"install.py: {message}", file=sys.stderr)
    raise SystemExit(1)


def run(command, cwd=None):
    """Run a command with inherited stdio; True when it succeeded."""
    print(f"$ {' '.join(command)}", flush=True)
    return subprocess.run(command, cwd=cwd).returncode == 0


def confirm(question, default=True):
    suffix = " [Y/n] " if default else " [y/N] "
    while True:
        try:
            answer = input(question + suffix).strip().lower()
        except (EOFError, KeyboardInterrupt):
            print()
            return False
        if not answer:
            return default
        if answer in ("y", "yes"):
            return True
        if answer in ("n", "no"):
            return False
        print("please answer y or n")


# ---- environment ------------------------------------------------------------


def check_cmake():
    try:
        output = subprocess.run(
            ["cmake", "--version"], capture_output=True, text=True
        ).stdout
    except FileNotFoundError:
        fail("can not detect cmake, install cmake or add it to env")
    match = re.search(r"cmake version (\d+)\.(\d+)(?:\.(\d+))?", output)
    if not match:
        fail("cannot read the version of the installed cmake")
    version = tuple(int(part or 0) for part in match.groups())
    if version < CMAKE_MINIMUM:
        found = ".".join(str(part) for part in version)
        needed = ".".join(str(part) for part in CMAKE_MINIMUM)
        fail(f"CMakePresets needs cmake {needed} or newer, found {found}")


def choose_preset(system):
    if system == "Linux":
        return "linux-gcc-release"
    if system == "Darwin":
        return "macos-release"
    fail(f"this script installs on Linux and macOS only, not on {system}")


BUILD_SUBMODULES = ("external/LC-ArgParser",)


def missing_submodules():
    """Build submodules whose working tree is empty."""
    missing = []
    for path in BUILD_SUBMODULES:
        try:
            if not any((SOURCE_DIR / path).iterdir()):
                missing.append(path)
        except OSError:
            missing.append(path)
    return missing


def choose_generator(build_dir):
    """Unix Makefiles instead of the presets' Ninja: make is on every POSIX
    machine, Ninja is not, and this script is for machines that are not set up
    for development.  An existing build directory keeps its generator, because
    CMake refuses a second one."""
    cache = build_dir / "CMakeCache.txt"
    try:
        existing = GENERATOR_LINE.search(cache.read_text(errors="replace"))
    except OSError:
        existing = None
    return existing.group(1) if existing else "Unix Makefiles"


# ---- steps ------------------------------------------------------------------


def build(build_dir, jobs):
    return run(["cmake", "--build", str(build_dir), "--parallel", str(jobs)])


def install(build_dir, prefix):
    """Return "installed", "declined" or "failed"."""
    command = ["cmake", "--install", str(build_dir), "--prefix", str(prefix)]
    if not confirm(
        "Will install tsubaki to "
        + str(prefix)
        + ", tsubaki.1 to "
        + "/tmp/tmpinstall/share/man/man1/"
        + ", \nInstall with sudo?",
        default=True,
    ):
        print(f"Nothing installed; the command was:\n  {' '.join(command)}")
        return "declined"
    return "installed" if run(["sudo", *command]) else "failed"


# ---- entry point ------------------------------------------------------------


def main():
    prefix = Path(DEFAULT_PREFIX)
    beta = False
    fresh = False
    preset = ""

    i = 1
    if len(sys.argv) > 1:
        while True:
            if sys.argv[i] == "--beta":
                beta = True
            elif sys.argv[i] == "--fresh":
                fresh = True
            elif sys.argv[i] == "--preset":
                if i == len(sys.argv) - 1:
                    fail(
                        "--preset needs value; usage: install.py [prefix] [--beta] [--fresh]"
                    )
                else:
                    preset = sys.argv[i + 1]
                    i += 1
            elif prefix != DEFAULT_PREFIX:
                print(prefix)
                fail(
                    "too many paths specified; usage: install.py [prefix] [--beta] [--fresh]"
                )
            else:
                prefix = Path(sys.argv[i])
            i += 1
            if i == len(sys.argv):
                break

    check_cmake()
    system = platform.system()
    machine = platform.machine()

    if preset == "":
        preset = choose_preset(system)
    build_dir = SOURCE_DIR / "build" / preset

    missing = missing_submodules()
    if missing:
        if not (SOURCE_DIR / ".git").exists():
            fail(
                f"{', '.join(missing)} is empty and this is not a git "
                "checkout; clone with --recursive"
            )
        if not shutil.which("git"):
            fail("git is not installed, so the submodule cannot be fetched")

    print("\nTsubaki-Next installer\n")
    print(f"  system     {system} ({machine})")
    print(f"  preset     {preset}")
    print(f"  build      {build_dir}")
    print(f"  install    {prefix}")
    if missing:
        print(f"  submodule  {' '.join(missing)} is empty and will be fetched")
    print()

    if not confirm("Configure and build this configuration?", default=True):
        print("Nothing done.")
        return 0

    configure = [
        "cmake",
        "--preset",
        preset,
        "-G",
        choose_generator(build_dir),
        "-DBUILD_TESTING=OFF",
    ]

    if beta:
        configure.append("-DTSUBAKI_BETA=ON")
    if fresh:
        configure.append("--fresh")

    build_ok = True
    if missing:
        build_ok = run(
            ["git", "submodule", "update", "--init", "--", *missing], cwd=SOURCE_DIR
        )
        if not build_ok:
            print("\ninstall.py: git submodule update failed", file=sys.stderr)
    if build_ok:
        build_ok = run(configure, cwd=SOURCE_DIR)
        if not build_ok:
            print("\ninstall.py: configure failed", file=sys.stderr)
    if build_ok:
        build_ok = build(build_dir, os.cpu_count() or 1)
        if not build_ok:
            print("\ninstall.py: build failed", file=sys.stderr)

    if not build_ok:
        print("Nothing installed.")
        return 1

    result = install(build_dir, prefix)
    if result == "failed":
        print("\ninstall.py: install failed", file=sys.stderr)
        return 1
    if result == "declined":
        return 0 if build_ok else 1
    print(f"\nInstalled: {prefix / 'bin' / 'tsubaki'}")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        print("\nAborted.")
        sys.exit(130)

# This script is partially assisted by DeepSeek.

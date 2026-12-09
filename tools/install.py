#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
# Copyright (C) 2026 Lawrence Charland
"""Build, test and install Tsubaki-Next.

    tools/install.py              # install to /usr/local
    tools/install.py ./_stage     # install to another prefix

Picks the release preset for this machine -- linux-gcc-release or
macos-release, or the matching configuration with TSUBAKI_NOSSL when there is
no usable OpenSSL -- fetches an empty submodule, configures the preset into
build/<preset>, builds, runs ctest and only then asks whether to install.  The
build directory is kept, so a second run is incremental.

The only argument is the installation prefix.  There is deliberately no way
to pass CMake options or to pick a build type: the preset decides, and the
script only asks the machine two questions (which system, which OpenSSL).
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
DEFAULT_PREFIX = "/usr/local"

LIBRESSL_VERSION = re.compile(r"#\s*define\s+LIBRESSL_VERSION_NUMBER")
OPENSSL_VERSION_TEXT = re.compile(
    r'#\s*define\s+OPENSSL_VERSION_TEXT\s+"([^"]*)"')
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
        output = subprocess.run(["cmake", "--version"], capture_output=True,
                                text=True).stdout
    except FileNotFoundError:
        fail("cmake is not installed")
    match = re.search(r"cmake version (\d+)\.(\d+)(?:\.(\d+))?", output)
    if not match:
        fail("cannot read the version of the installed cmake")
    version = tuple(int(part or 0) for part in match.groups())
    if version < CMAKE_MINIMUM:
        found = ".".join(str(part) for part in version)
        needed = ".".join(str(part) for part in CMAKE_MINIMUM)
        fail(f"CMakePresets needs cmake {needed} or newer, found {found}")


def pkg_config_include_dir():
    pkg_config = shutil.which("pkg-config")
    if not pkg_config:
        return None
    result = subprocess.run([pkg_config, "--variable=includedir", "openssl"],
                            capture_output=True, text=True)
    if result.returncode != 0 or not result.stdout.strip():
        return None
    return Path(result.stdout.strip())


def sdk_include_dir():
    result = subprocess.run(["xcrun", "--show-sdk-path"], capture_output=True,
                            text=True)
    if result.returncode != 0 or not result.stdout.strip():
        return None
    return Path(result.stdout.strip(), "usr", "include")


def openssl_include_dirs():
    """Where a compiler would plausibly find <openssl/opensslv.h>."""
    directories = []
    root = os.environ.get("OPENSSL_ROOT_DIR")
    if root:
        directories.append(Path(root, "include"))
    from_pkg_config = pkg_config_include_dir()
    if from_pkg_config:
        directories.append(from_pkg_config)
    if platform.system() == "Darwin":
        directories += [
            Path("/opt/homebrew/opt/openssl@3/include"),
            Path("/usr/local/opt/openssl@3/include"),
            Path("/opt/homebrew/include"),
            Path("/usr/local/include"),
            Path("/opt/local/include"),
        ]
        from_sdk = sdk_include_dir()
        if from_sdk:
            directories.append(from_sdk)
    else:
        directories += [Path("/usr/local/include"), Path("/usr/include")]
    return directories


def find_openssl():
    """Return (description, usable).  The header names the library; the
    version numbers in it are the only place LibreSSL admits to being
    LibreSSL, which CMake refuses."""
    for directory in openssl_include_dirs():
        header = directory / "openssl" / "opensslv.h"
        try:
            text = header.read_text(errors="replace")
        except OSError:
            continue
        if LIBRESSL_VERSION.search(text):
            return f"LibreSSL at {directory}, which Tsubaki-Next cannot use", False
        match = OPENSSL_VERSION_TEXT.search(text)
        name = match.group(1) if match else "OpenSSL of unknown version"
        return f"{name} ({directory})", True
    return "not found", False


def check_toolchain(system):
    """The preset names the compiler, so check what it names."""
    if system == "Linux":
        compiler = Path("/usr/bin/g++")
        if not compiler.is_file():
            fail("the linux-gcc-* presets expect /usr/bin/g++; install g++")
        result = subprocess.run([str(compiler), "--version"],
                                capture_output=True, text=True)
        first_line = result.stdout.splitlines()[0] if result.stdout else "g++"
        return first_line
    result = subprocess.run(["xcode-select", "-p"], capture_output=True,
                            text=True)
    if result.returncode != 0:
        fail("the macOS presets need the Xcode command line tools; run "
             "xcode-select --install")
    return result.stdout.strip()


def choose_preset(system, use_openssl):
    """Return (preset, extra cache arguments)."""
    if system == "Linux":
        if use_openssl:
            return "linux-gcc-release", []
        return "linux-gcc-nossl-release", []
    if system == "Darwin":
        # macOS has no *-nossl preset; the base preset takes the switch.
        return "macos-release", ([] if use_openssl else ["-DTSUBAKI_NOSSL=ON"])
    fail(f"this script installs on Linux and macOS only, not on {system}")


def missing_submodules():
    """Submodule paths from .gitmodules whose working tree is still empty."""
    try:
        text = (SOURCE_DIR / ".gitmodules").read_text()
    except OSError:
        return []
    missing = []
    for path in re.findall(r"^\s*path\s*=\s*(.+?)\s*$", text, re.MULTILINE):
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


def test(build_dir):
    return run(["ctest", "--test-dir", str(build_dir), "--output-on-failure"])


def prefix_writable(prefix):
    probe = prefix
    while not probe.exists():
        if probe.parent == probe:
            return False
        probe = probe.parent
    return os.access(probe, os.W_OK)


def install(build_dir, prefix):
    """Return "installed", "declined" or "failed"."""
    command = ["cmake", "--install", str(build_dir), "--prefix", str(prefix)]
    if prefix_writable(prefix):
        return "installed" if run(command) else "failed"
    print(f"\n{prefix} is not writable as {os.environ.get('USER', 'you')}.")
    if not confirm("Install with sudo?", default=True):
        print(f"Nothing installed; the command was:\n  {' '.join(command)}")
        return "declined"
    return "installed" if run(["sudo", *command]) else "failed"


# ---- entry point ------------------------------------------------------------


def parse_arguments():
    arguments = sys.argv[1:]
    if len(arguments) > 1:
        fail("too many arguments; usage: install.py [prefix]")
    return arguments[0] if arguments else DEFAULT_PREFIX


def main():
    prefix = Path(os.path.abspath(os.path.expanduser(parse_arguments())))

    check_cmake()
    system = platform.system()
    machine = platform.machine()

    description, use_openssl = find_openssl()
    preset, extra_cache = choose_preset(system, use_openssl)
    compiler = check_toolchain(system)
    build_dir = SOURCE_DIR / "build" / preset

    missing = missing_submodules()
    if missing:
        if not (SOURCE_DIR / ".git").exists():
            fail(f"{', '.join(missing)} is empty and this is not a git "
                 "checkout; clone with --recursive")
        if not shutil.which("git"):
            fail("git is not installed, so the submodule cannot be fetched")

    print("\nTsubaki-Next installer\n")
    print(f"  system     {system} ({machine})")
    print(f"  compiler   {compiler}")
    print(f"  OpenSSL    {description}")
    print(f"  preset     {preset}")
    if extra_cache:
        print(f"  options    {' '.join(extra_cache)}")
    print(f"  build      {build_dir}")
    print(f"  install    {prefix}")
    if missing:
        print(f"  submodule  {' '.join(missing)} is empty and will be fetched")
    if use_openssl:
        print("  tests      ctest")
    else:
        print("  tests      none: this configuration builds no test binary")
    if not use_openssl:
        print("\nWithout OpenSSL only dynamic providers are available; every "
              "built-in algorithm is OpenSSL's.")
    print()

    if not confirm("Configure and build this configuration?", default=True):
        print("Nothing done.")
        return 0

    configure = ["cmake", "--preset", preset, "-G", choose_generator(build_dir)]
    configure += extra_cache
    build_ok = True
    if missing:
        build_ok = run(["git", "submodule", "update", "--init"], cwd=SOURCE_DIR)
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

    tests_ok = True
    if build_ok and use_openssl:
        tests_ok = test(build_dir)
        if not tests_ok:
            print("\ninstall.py: tests failed", file=sys.stderr)

    if build_ok and tests_ok:
        question = f"Install to {prefix}?"
    elif not build_ok:
        question = "The build failed; install whatever was produced anyway?"
    else:
        question = "Tests failed; install anyway?"
    if not confirm(question, default=build_ok and tests_ok):
        print("Nothing installed.")
        return 0 if build_ok and tests_ok else 1

    result = install(build_dir, prefix)
    if result == "failed":
        print("\ninstall.py: install failed", file=sys.stderr)
        return 1
    if result == "declined":
        return 0 if build_ok and tests_ok else 1
    print(f"\nInstalled: {prefix / 'bin' / 'tsubaki'}")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        print("\nAborted.")
        sys.exit(130)

# This script is partially assisted by DeepSeek.

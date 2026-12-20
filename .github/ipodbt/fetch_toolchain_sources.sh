#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
#
# Fetch the source tarballs of Rockbox's ARM compiler into the directory
# rockboxdev.sh downloads to, so that it finds them there and fetches nothing.
# For .github/workflows/ipodbt.yml; copied from brianzhouzc/iPodBT,
# ipod-firmware/tools/fetch_toolchain_sources.sh at 6debad5.
#
# rockboxdev.sh tries one mirror (mirrors.kernel.org) once for each file and,
# when that fails, stops without building and without an error status. This
# tries several mirrors, with retries, and keeps a file only if its SHA-256 is
# the one below, so the compiler is built from the same sources whichever
# mirror served them.
#
# The files are those rockboxdev.sh at the Rockbox commit dependencies.lock
# pins (10ec9bd) downloads for target "a": binutils 2.38 and GCC 9.5.0, and the
# GMP, MPFR, MPC and ISL it unpacks into their source trees. The sums were
# checked on 2026-12-18 against two separate sets of mirrors. When
# dependencies.lock moves Rockbox, check this list against its rockboxdev.sh.
#
# Usage: bash fetch_toolchain_sources.sh download-dir
#   download-dir is the --dlwhere given to rockboxdev.sh.
set -euo pipefail

DEST="${1:?usage: fetch_toolchain_sources.sh download-dir}"

# file, SHA-256, then the directories to fetch it from, in order
SOURCES=(
    "binutils-2.38.tar.xz e316477a914f567eccc34d5d29785b8b0f5a10208d36bbacedcc39048ecfe024
        https://ftp.gnu.org/gnu/binutils
        https://sourceware.org/pub/binutils/releases
        https://ftpmirror.gnu.org/binutils
        https://mirrors.kernel.org/gnu/binutils"
    "gcc-9.5.0.tar.xz 27769f64ef1d4cd5e2be8682c0c93f9887983e6cfd1a927ce5a0a2915a95cf8f
        https://ftp.gnu.org/gnu/gcc/gcc-9.5.0
        https://sourceware.org/pub/gcc/releases/gcc-9.5.0
        https://ftpmirror.gnu.org/gcc/gcc-9.5.0
        https://mirrors.kernel.org/gnu/gcc/gcc-9.5.0"
    "gmp-6.1.2.tar.bz2 5275bb04f4863a13516b2f39392ac5e272f5e1bb8057b18aec1c9b79d73d8fb2
        https://ftp.gnu.org/gnu/gmp
        https://gmplib.org/download/gmp
        https://ftpmirror.gnu.org/gmp
        https://mirrors.kernel.org/gnu/gmp"
    "mpfr-4.1.1.tar.xz ffd195bd567dbaffc3b98b23fd00aad0537680c9896171e44fe3ff79e28ac33d
        https://ftp.gnu.org/gnu/mpfr
        https://www.mpfr.org/mpfr-4.1.1
        https://ftpmirror.gnu.org/mpfr
        https://mirrors.kernel.org/gnu/mpfr"
    "mpc-1.2.1.tar.gz 17503d2c395dfcf106b622dc142683c1199431d095367c6aacba6eec30340459
        https://ftp.gnu.org/gnu/mpc
        https://ftpmirror.gnu.org/mpc
        https://mirrors.kernel.org/gnu/mpc"
    "isl-0.18.tar.bz2 6b8b0fd7f81d0a957beb3679c81bbb34ccc7568d5682844d8924424a0dadcb1b
        https://gcc.gnu.org/pub/gcc/infrastructure
        https://sourceware.org/pub/gcc/infrastructure
        https://libisl.sourceforge.io"
)

sha256_of() {
    sha256sum "$1" | cut -d' ' -f1
}

# Shown as a warning on the run's summary page when on GitHub Actions
warn() {
    if [ "${GITHUB_ACTIONS:-}" = true ]; then
        echo "::warning::$*"
    else
        echo "warning: $*" >&2
    fi
}

# fetch FILE SHA256 DIR...
fetch() {
    local file="$1" sum="$2"
    shift 2
    local out="$DEST/$file" part="$DEST/$file.part" round url

    if [ -f "$out" ]; then
        if [ "$(sha256_of "$out")" = "$sum" ]; then
            echo "have $file"
            return 0
        fi
        echo "$file is there but its SHA-256 is wrong, fetching it again"
        rm -f "$out"
    fi

    # Twice round the mirrors, each with curl's own retries; a transfer that
    # stays under 10 KiB/s for a minute counts as failed
    for round in 1 2; do
        for url in "$@"; do
            echo "fetch $url/$file"
            rm -f "$part"
            if curl -fsSL --retry 2 --retry-all-errors --retry-delay 5 \
                    --connect-timeout 30 --speed-limit 10240 --speed-time 60 \
                    -o "$part" "$url/$file"; then
                if [ "$(sha256_of "$part")" = "$sum" ]; then
                    mv "$part" "$out"
                    if [ "$url" != "$1" ] || [ "$round" != 1 ]; then
                        warn "$file came from $url (round $round), not $1"
                    fi
                    echo "ok   $file"
                    return 0
                fi
                echo "     $url gave $file with SHA-256 $(sha256_of "$part"), not $sum"
            fi
        done
        if [ "$round" = 1 ]; then
            sleep 30
        fi
    done
    rm -f "$part"
    echo "error: no mirror gave $file with SHA-256 $sum" >&2
    return 1
}

mkdir -p "$DEST"
failed=0
for entry in "${SOURCES[@]}"; do
    # shellcheck disable=SC2086 # split the entry into file, sum and mirrors
    fetch $entry || failed=1
done
exit "$failed"

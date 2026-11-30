#!/bin/sh
# SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
#
# SPDX-License-Identifier: MIT

# Builds Clankerino on Linux, macOS or FreeBSD.
# Dependencies are the same as upstream. See BUILDING_ON_LINUX.md,
# BUILDING_ON_MAC.md and BUILDING_ON_FREEBSD.md. On Windows, use build.ps1.

set -eu

root=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
build_dir=${1:-"$root/build"}

if command -v nproc >/dev/null 2>&1; then
    jobs=$(nproc)
elif command -v sysctl >/dev/null 2>&1; then
    jobs=$(sysctl -n hw.ncpu)
else
    jobs=4
fi

case $(uname -s) in
    Linux)
        cmake -S "$root" -B "$build_dir" \
            -DCMAKE_BUILD_TYPE=Release \
            -DFORCE_JSON_GENERATION=Off
        ;;
    Darwin)
        prefix=
        if [ -d /opt/homebrew/opt/qt@6 ]; then
            prefix=/opt/homebrew/opt/qt@6
        elif [ -d /usr/local/opt/qt@6 ]; then
            prefix=/usr/local/opt/qt@6
        fi
        cmake -S "$root" -B "$build_dir" \
            -DCMAKE_BUILD_TYPE=Release \
            -DCMAKE_PREFIX_PATH="$prefix" \
            -DFORCE_JSON_GENERATION=Off
        ;;
    FreeBSD)
        cmake -S "$root" -B "$build_dir" \
            -DCMAKE_BUILD_TYPE=Release \
            -DUSE_SYSTEM_QTKEYCHAIN=ON \
            -DSKIP_JSON_GENERATION=ON
        ;;
    *)
        echo "Unsupported system: $(uname -s). On Windows run scripts/build.ps1" >&2
        exit 1
        ;;
esac

cmake --build "$build_dir" --parallel "$jobs"
echo "Built in $build_dir"

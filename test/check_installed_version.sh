#!/bin/sh
#
# check_installed_version.sh: check that the installed librcsc reports the
# version written in VERSION.txt in all the ways that the programs using librcsc
# can see.
#
# Usage: test/check_installed_version.sh <PREFIX> <SourceDir>
#
# PREFIX is the installation directory of librcsc installed by CMake or
# Autotools, and SourceDir is the source directory that has VERSION.txt.
# These must be the version in VERSION.txt:
#   - RCSC_VERSION_NUMBER and RCSC_VERSION_STRING of PREFIX/include/rcsc/version.h
#   - rcsc::version() and rcsc::copyright() of PREFIX/lib*/librcsc.so
#     (a small program is compiled, linked with the library, and run)
#   - "#if RCSC_VERSION_NUMBER < N" accepts this version for N of this version,
#     and rejects it for N of a newer version
#   - PREFIX/bin/librcsc-config --version
#   - the version of librcsc.pc by pkg-config (skipped without pkg-config)
# The version of the CMake package (librcscConfigVersion.cmake, only in the
# CMake build) is checked by the "find_package" test.
#
# The compiler is c++, or the environment variable CXX.
#
# This is run by the "installed_version" test of CTest, and by
# "cmake-helper.sh check-version PREFIX" (the CI runs it for Autotools).
# See docs/plan/2026-12-24-00_version-check.md S11.
#
# Exit status: 0 if OK, 1 if not, 2 for a usage error.

set -u

if [ $# -ne 2 ]; then
    echo "Usage: $0 <PREFIX> <SourceDir>" >&2
    exit 2
fi
prefix=$1
src_dir=$2
if [ ! -f "$prefix/include/rcsc/version.h" ]; then
    echo "$prefix: librcsc is not installed (no include/rcsc/version.h)" >&2
    exit 2
fi
if [ ! -f "$src_dir/VERSION.txt" ]; then
    echo "$src_dir: not the source directory of librcsc (no VERSION.txt)" >&2
    exit 2
fi

expected=$(cat "$src_dir/VERSION.txt")
expected_number=$(printf '%s' "$expected" | tr -d .)

# lib, lib64, or lib/<architecture>
library=
for f in "$prefix"/lib*/librcsc.so "$prefix"/lib/*/librcsc.so "$prefix"/lib*/librcsc.dylib; do
    if [ -f "$f" ]; then
        library=$f
        break
    fi
done
if [ -z "$library" ]; then
    echo "$prefix/lib: librcsc.so is not found" >&2
    exit 1
fi
lib_dir=$(cd "$(dirname "$library")" && pwd)

work_dir=$(mktemp -d) || exit 1
trap 'rm -rf "$work_dir"' EXIT

status=0

# check NAME ACTUAL EXPECTED
check()
{
    if [ "$2" = "$3" ]; then
        echo "  $1: $2"
    else
        echo "  $1: $2 ERROR: expected $3"
        status=1
    fi
}

compile()
{
    "${CXX:-c++}" -std=c++20 -I"$prefix/include" "$@"
}

echo "VERSION.txt: $expected ($prefix)"

# the header file and the library
cat > "$work_dir/version.cpp" <<'EOF'
#include <rcsc/version.h>
#include <cstring>
#include <iostream>

int
main()
{
    std::cout << RCSC_VERSION_NUMBER << '\n'
              << RCSC_VERSION_STRING << '\n'
              << rcsc::version() << '\n'
              << ( std::strstr( rcsc::copyright(), RCSC_VERSION_STRING ) ? "yes" : "no" ) << '\n';
    return 0;
}
EOF
if compile -o "$work_dir/version" "$work_dir/version.cpp" \
           -L"$lib_dir" -lrcsc -Wl,-rpath,"$lib_dir"; then
    # LD_LIBRARY_PATH is searched before the recorded library path
    output=$(env -u LD_LIBRARY_PATH "$work_dir/version")
    check "RCSC_VERSION_NUMBER" "$(echo "$output" | sed -n 1p)" "$expected_number"
    check "RCSC_VERSION_STRING" "$(echo "$output" | sed -n 2p)" "$expected"
    check "rcsc::version()" "$(echo "$output" | sed -n 3p)" "$expected"
    check "the version is in rcsc::copyright()" "$(echo "$output" | sed -n 4p)" "yes"
else
    echo "  ERROR: the program using rcsc/version.h cannot be compiled"
    status=1
fi

# #if, as the programs using librcsc do
cat > "$work_dir/require.cpp" <<'EOF'
#include <rcsc/version.h>
#if RCSC_VERSION_NUMBER < REQUIRED_VERSION
#error "librcsc is too old"
#endif
EOF
accepted=no
compile -fsyntax-only -DREQUIRED_VERSION="$expected_number" "$work_dir/require.cpp" && accepted=yes
check "accepted by #if of $expected_number" "$accepted" "yes"
newer=$((expected_number + 1))
accepted=no
compile -fsyntax-only -DREQUIRED_VERSION="$newer" "$work_dir/require.cpp" 2>/dev/null && accepted=yes
check "accepted by #if of $newer" "$accepted" "no"

# librcsc-config
check "librcsc-config --version" "$("$prefix/bin/librcsc-config" --version)" "$expected"

# pkg-config (PKG_CONFIG_LIBDIR: only librcsc.pc in PREFIX is searched)
if pkg-config --version >/dev/null 2>&1; then
    check "pkg-config --modversion" \
          "$(PKG_CONFIG_PATH='' PKG_CONFIG_LIBDIR="$lib_dir/pkgconfig" pkg-config --modversion librcsc)" \
          "$expected"
else
    echo "  pkg-config: not found (skipped)"
fi

if [ "$status" -eq 0 ]; then
    echo "OK: the installed librcsc reports the version in VERSION.txt"
fi
exit $status

#!/bin/sh
#
# check_library_contents.sh: check what librcsc.so contains.
#
# Usage: test/check_library_contents.sh <librcsc.so> <SourceDir>
#
# - librcsc.so must not export the symbols of the bundled simdjson
#   (rcsc/rcg/simdjson/). A program using librcsc may use another version of
#   simdjson, and the symbols would collide.
# - A stripped copy of librcsc.so must not contain the path of the source tree.
#   __FILE__ would be the absolute path of the source file in the CMake build,
#   and the library would carry the path of the machine where it was built.
#
# <librcsc.so> is the built library (build/rcsc/librcsc.so for CMake,
# rcsc/.libs/librcsc.so for Autotools) or an installed one. <SourceDir> is the
# source tree of librcsc that the library was built from.
#
# The CI runs this script after building librcsc.
# See docs/plan/2026-12-21-00_maintenance.md 4.2.
#
# Exit status: 0 if OK, 1 if not, 2 for a usage error.

set -u

usage()
{
    echo "Usage: $0 <librcsc.so> <SourceDir>" >&2
}

if [ $# -ne 2 ]; then
    usage
    exit 2
fi

library=$1
src_dir=$2
if [ ! -f "$library" ]; then
    echo "$library: no such file" >&2
    exit 2
fi
if [ ! -d "$src_dir/rcsc" ]; then
    echo "$src_dir: not the source directory of librcsc (no rcsc/)" >&2
    exit 2
fi
for cmd in nm strip strings; do
    if ! command -v "$cmd" > /dev/null 2>&1; then
        echo "$cmd: not found" >&2
        exit 2
    fi
done

# the source tree, as given and without symbolic links
src_logical=$(cd "$src_dir" && pwd -L)
src_physical=$(cd "$src_dir" && pwd -P)

status=0

# the exported symbols of simdjson (the functions of simdjson, and those taking
# the types of simdjson, e.g. the members of rcsc::rcg::ParserSimdJSON::Impl)
symbols=$(nm -D -C --defined-only "$library" | grep -F 'simdjson::')
count=$(printf '%s' "$symbols" | grep -c .)
if [ "$count" -eq 0 ]; then
    echo "OK: no exported symbol of simdjson"
else
    echo "NG: $count exported symbols of simdjson, e.g."
    printf '%s\n' "$symbols" | head -n 5 | sed 's/^/  /'
    status=1
fi

# the path of the source tree in the strings of a stripped copy
tmp_dir=$(mktemp -d) || exit 2
trap 'rm -rf "$tmp_dir"' EXIT
if ! strip -o "$tmp_dir/stripped.so" "$library"; then
    echo "$library: strip failed" >&2
    exit 2
fi
paths=$(strings "$tmp_dir/stripped.so" | grep -F -e "$src_logical/" -e "$src_physical/")
count=$(printf '%s' "$paths" | grep -c .)
if [ "$count" -eq 0 ]; then
    echo "OK: no string contains the source tree ($src_physical)"
else
    echo "NG: $count strings contain the source tree ($src_physical), e.g."
    printf '%s\n' "$paths" | head -n 5 | sed 's/^/  /'
    status=1
fi

exit $status

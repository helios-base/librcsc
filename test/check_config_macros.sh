#!/bin/sh
#
# check_config_macros.sh: check that config.h defines the HAVE_ macros used by
# the sources of librcsc.
#
# Usage: test/check_config_macros.sh <SourceDir> <config.h> [<config.h> ...]
#
# The HAVE_ macros used by the sources (the .h and .cpp files in rcsc/ and src/,
# except the third-party code rcsc/rcg/simdjson/ and the obsolete/ directories)
# are listed, with whether each config.h defines them. config.h is made by CMake
# (config.h in the build directory) or by configure (config.h in the top build
# directory). HAVE_CONFIG_H is not listed, because both builds give it by
# -DHAVE_CONFIG_H.
#
# Every macro used by the sources must be defined in every config.h, except the
# optional features HAVE_LIBZ and HAVE_LIBDEFLATE, which are only listed. Then
# CMake and Autotools define the same macros used by the sources. A misspelled
# macro (e.g. HAVE_CONFIG for HAVE_CONFIG_H) and a macro whose check is missing
# in CMakeLists.txt or configure.ac are reported as errors.
#
# The CI runs this script after configuring librcsc.
# See docs/plan/2026-12-16-00_cxx20-migration.md S9 and 4.6.
#
# Exit status: 0 if OK, 1 if not, 2 for a usage error.

set -u

optional="HAVE_LIBZ HAVE_LIBDEFLATE"

usage()
{
    echo "Usage: $0 <SourceDir> <config.h> [<config.h> ...]" >&2
}

if [ $# -lt 2 ]; then
    usage
    exit 2
fi

src_dir=$1
shift
if [ ! -d "$src_dir/rcsc" ] || [ ! -d "$src_dir/src" ]; then
    echo "$src_dir: not the source directory of librcsc (no rcsc/ or src/)" >&2
    exit 2
fi
for config in "$@"; do
    if [ ! -f "$config" ]; then
        echo "$config: no such file" >&2
        exit 2
    fi
done

# the HAVE_ macros used by the sources
macros=$(cd "$src_dir" \
             && find rcsc src \( -name '*.h' -o -name '*.cpp' \) \
                     -not -path 'rcsc/rcg/simdjson/*' -not -path '*/obsolete/*' -print \
             | sort | xargs grep -ohE '\bHAVE_[A-Za-z0-9_]+' \
             | sort -u | grep -vx 'HAVE_CONFIG_H')
if [ -z "$macros" ]; then
    echo "no HAVE_ macros are found in $src_dir/rcsc and $src_dir/src" >&2
    exit 1
fi

# (no loop variable here: the functions of sh share the variables with the caller)
is_optional()
{
    case " $optional " in
        *" $1 "*) return 0 ;;
    esac
    return 1
}

# the files that use the macro (to report an error)
users()
{
    (cd "$src_dir" \
         && find rcsc src \( -name '*.h' -o -name '*.cpp' \) \
                 -not -path 'rcsc/rcg/simdjson/*' -not -path '*/obsolete/*' -print \
         | sort | xargs grep -lw "$1" | tr '\n' ' ')
}

echo "HAVE_ macros used by the sources: $(echo "$macros" | wc -l)"
echo "config.h: $*"

status=0
for m in $macros; do
    line=$(printf '  %-22s' "$m")
    missing=
    for config in "$@"; do
        if grep -qE "^#define $m([[:space:]]|\$)" "$config"; then
            line="$line yes"
        else
            line="$line no"
            missing="$missing $config"
        fi
    done
    if [ -n "$missing" ]; then
        if is_optional "$m"; then
            line="$line (optional)"
        else
            line="$line ERROR: not defined in$missing (used by $(users "$m"))"
            status=1
        fi
    fi
    echo "$line"
done

if [ "$status" -eq 0 ]; then
    echo "OK: the macros used by the sources are defined (except the optional ones)"
fi
exit $status

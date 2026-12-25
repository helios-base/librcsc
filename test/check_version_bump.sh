#!/bin/sh
#
# check_version_bump.sh: check that the version in VERSION.txt is raised when
# the library is changed.
#
# Usage: test/check_version_bump.sh <BASE> [<HEAD>]
#        test/check_version_bump.sh --format <VERSION>
#
# BASE is the commit to compare with: the branch into which the change is merged
# (e.g. origin/develop), or the commit before a push. HEAD is the commit to
# check. Without HEAD, the files in the working tree are checked (the files not
# added to git are ignored). With --format, only the format of VERSION is checked.
#
# These are errors:
#   - the version is not YYYYMMDD.NN, a date in the calendar and a number from 01
#     to 99 (e.g. 20260230.01 is an error)
#   - the library files are changed, but the version is not raised
#   - the version is changed, but it is not newer than the version of BASE
#   - the version is raised, but RELEASE_NOTES.md still has "## Unreleased", or
#     has the heading of another version newer than that of BASE
# If BASE does not have VERSION.txt, the versions are not compared.
#
# The library files are the files in rcsc/, except the tests, the build settings,
# and the files that are not used by the build, and the templates of librcsc.pc,
# librcsc-config, and librcscConfig.cmake (see is_library_file). The changes made
# after the branch left BASE are checked.
#
# The CI runs this script for the pull requests and for the pushes to master and
# develop. bump-version.sh, which raises the version, also runs it.
# See docs/versioning.md, and docs/plan/2026-12-24-00_version-check.md S7, S12.
#
# Exit status: 0 if OK, 1 if not, 2 for a usage error.

set -u

# is_version VERSION: whether the version is YYYYMMDD.NN
is_version()
{
    printf '%s\n' "$1" | awk '
        NR == 1 && /^[0-9][0-9][0-9][0-9][0-9][0-9][0-9][0-9]\.[0-9][0-9]$/ {
            y = substr($0, 1, 4) + 0; m = substr($0, 5, 2) + 0; d = substr($0, 7, 2) + 0
            split("31 28 31 30 31 30 31 31 30 31 30 31", days, " ")
            if (y % 4 == 0 && (y % 100 != 0 || y % 400 == 0)) days[2] = 29
            ok = (1 <= m && m <= 12 && 1 <= d && d <= days[m] && 1 <= substr($0, 10, 2) + 0)
        }
        END { exit !(ok && NR == 1) }'
}
format="YYYYMMDD.NN (a date and a number, e.g. 20270105.01)"

if [ $# -eq 2 ] && [ "$1" = --format ]; then
    if ! is_version "$2"; then
        echo "ERROR: the version must be $format: $2" >&2
        exit 1
    fi
    exit 0
fi
if [ $# -lt 1 ] || [ 2 -lt $# ] || [ "$1" = --format ]; then
    echo "Usage: $0 <BASE> [<HEAD>]" >&2
    echo "       $0 --format <VERSION>" >&2
    exit 2
fi
base=$1
head=${2:-}

cd "$(dirname "$0")/.." || exit 2

for rev in "$base" ${head:+"$head"}; do
    if ! git rev-parse --quiet --verify "$rev^{commit}" >/dev/null; then
        echo "$0: the commit is not found: $rev" >&2
        exit 2
    fi
done

status=0

error()
{
    echo "ERROR: $*" >&2
    status=1
}

# read_file REV PATH: print the file of the commit, or of the working tree if REV
# is empty. Nothing is printed if there is no file.
read_file()
{
    if [ -n "$1" ]; then
        git show "$1:$2" 2>/dev/null
    elif [ -f "$2" ]; then
        cat "$2"
    fi
}

# number VERSION: the version as an integer, e.g. 2027010501
number()
{
    printf '%s' "$1" | tr -d .
}

# is_library_file PATH: whether the programs using librcsc can be affected by
# the file. An unknown kind of file in rcsc/ is taken as a library file.
# NOTE: Update docs/versioning.md at the same time.
is_library_file()
{
    case "$1" in
        librcsc.pc.in | librcsc-config.in | cmake/librcscConfig.cmake.in)
            return 0 ;;
        rcsc/*/test/* | rcsc/*/test_data/* | rcsc/*/test_*.cpp | rcsc/*_test.cpp)
            return 1 ;;
        rcsc/Makefile.am | rcsc/*/Makefile.am)
            return 1 ;;
        rcsc/*.txt | rcsc/*.pro | rcsc/*/LICENSE) # *.txt: CMakeLists.txt and the notes
            return 1 ;;
        rcsc/*)
            return 0 ;;
    esac
    return 1
}

# the version to check
version=$(read_file "$head" VERSION.txt)
if [ -z "$version" ]; then
    echo "ERROR: VERSION.txt is not found or empty" >&2
    exit 1
fi
if ! is_version "$version"; then
    echo "ERROR: the version in VERSION.txt must be $format: $version" >&2
    exit 1
fi

# The files are compared with the commit where the branch left BASE, so that the
# commits added to BASE after that are not taken as the changes of the branch.
if ! merge_base=$(git merge-base "$base" "${head:-HEAD}"); then
    echo "$0: no common commit with $base" >&2
    exit 2
fi
base_version=$(read_file "$base" VERSION.txt)
old_version=$(read_file "$merge_base" VERSION.txt)

library_files=$(
    git diff --name-only --no-renames "$merge_base" ${head:+"$head"} -- | while IFS= read -r file; do
        if is_library_file "$file"; then
            echo "$file"
        fi
    done
)
library_count=0
if [ -n "$library_files" ]; then
    library_count=$(printf '%s\n' "$library_files" | wc -l | tr -d ' ')
fi

echo "version: $version (${base_version:-no VERSION.txt} in $base)"
echo "changed library files: $library_count"

raised=no
if [ "$version" != "$old_version" ]; then
    raised=yes
fi

if [ -z "$base_version" ]; then
    echo "$base does not have VERSION.txt, so the versions are not compared."
elif ! is_version "$base_version"; then
    error "the version of $base must be $format: $base_version"
elif [ "$raised" = yes ]; then
    if [ "$(number "$version")" -le "$(number "$base_version")" ]; then
        error "the version $version must be newer than $base_version of $base."
    fi
elif [ 0 -lt "$library_count" ]; then
    error "the library is changed, but the version is not raised from $old_version."
    printf '%s\n' "$library_files" | head -n 10 | sed 's/^/  /' >&2
    if [ 10 -lt "$library_count" ]; then
        echo "  ... and $((library_count - 10)) more files" >&2
    fi
fi

# the headings of RELEASE_NOTES.md
if [ "$raised" = yes ]; then
    headings=$(read_file "$head" RELEASE_NOTES.md | sed -n 's/^## *//p')
    if printf '%s\n' "$headings" | grep -qx 'Unreleased *'; then
        error "the version is raised to $version, but RELEASE_NOTES.md still has \"## Unreleased\"."
    fi
    for heading in $(printf '%s\n' "$headings" | grep -xE '[0-9]{8}\.[0-9]{2}'); do
        if [ "$heading" != "$version" ] \
               && [ "$(number "${base_version:-0}")" -lt "$(number "$heading")" ]; then
            error "RELEASE_NOTES.md has the heading of $heading, but the version is $version."
        fi
    done
fi

if [ "$status" -eq 0 ]; then
    echo "OK"
else
    echo "Run \"git fetch origin\" and \"./bump-version.sh\", and commit the changes (see docs/versioning.md)." >&2
fi
exit $status

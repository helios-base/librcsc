#!/bin/sh
#
# bump-version.sh -- raise the version of librcsc
#
# Run "./bump-version.sh --help" for the usage.
# See docs/versioning.md, and docs/plan/2026-12-24-00_version-check.md S6.

set -eu

usage()
{
    cat <<'EOF'
Usage: ./bump-version.sh [OPTIONS]

Raise the version of librcsc for the changes of this branch. Run this before
making a pull request that changes the library, after "git fetch origin".

  - VERSION.txt: the new version is YYYYMMDD.NN, the date of today and the number
    of the version in the day. The number is 01, or the next number of the version
    of the base branch if that version was made today.
  - RELEASE_NOTES.md: the heading "## Unreleased" becomes the heading of the new
    version. If the version was already raised in this branch, the heading of
    that version is changed.

The files are only changed. Check them by "git diff", and commit them.

Options:
  --date YYYY-MM-DD  use this date instead of today
  --base REF         the base branch (default: origin/develop)
  -h, --help         show this help
EOF
}

die()
{
    echo "bump-version.sh: $*" >&2
    exit 1
}

# next_number VERSION: print the next version of the same day, e.g. 20270105.02 for
# 20270105.01. The exit status is 1 if there are 99 versions in the day.
next_number()
{
    printf '%s\n' "$1" | awk -F . '{ if (99 <= $2 + 0) exit 1; printf "%s.%02d\n", $1, $2 + 1 }'
}

# has_heading HEADING: whether RELEASE_NOTES.md (stdin) has the heading
has_heading()
{
    grep -qxE "## +$(printf '%s' "$1" | sed 's/\./\\./g') *"
}

date=
base=origin/develop
while [ $# -gt 0 ]; do
    case "$1" in
        --date)
            [ $# -ge 2 ] || die "--date requires a date (YYYY-MM-DD)"
            date=$2
            shift 2
            ;;
        --base)
            [ $# -ge 2 ] || die "--base requires a branch or a commit"
            base=$2
            shift 2
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        *)
            usage >&2
            die "unknown option: $1"
            ;;
    esac
done

cd "$(dirname "$0")"

git rev-parse --quiet --verify "$base^{commit}" >/dev/null \
    || die "the base branch is not found: $base (run \"git fetch origin\", or give --base)"

# the date (YYYYMMDD)
if [ -n "$date" ]; then
    case "$date" in
        [0-9][0-9][0-9][0-9]-[0-9][0-9]-[0-9][0-9]) ;;
        *) die "the date must be YYYY-MM-DD: $date" ;;
    esac
    today=$(printf '%s' "$date" | tr -d -)
    reason="the first version of the date given by --date"
else
    today=$(date +%Y%m%d)
    reason="the first version of today"
fi
test/check_version_bump.sh --format "$today.01" || die "not a date: $date"

# the new version
old_version=$(cat VERSION.txt)
base_version=$(git show "$base:VERSION.txt" 2>/dev/null) || base_version=
version=$today.01
if [ -n "$base_version" ]; then
    test/check_version_bump.sh --format "$base_version" || die "the version of $base is wrong"
    if [ "$today" -le "${base_version%.*}" ]; then
        version=$(next_number "$base_version") \
            || die "$base has the last version of the day: $base_version (give the next day by --date)"
        reason="the next number of $base_version, the version of $base"
    fi
fi

# the heading of RELEASE_NOTES.md to be changed: "Unreleased", or the version
# already raised in this branch (it is not in RELEASE_NOTES.md of the base branch)
unreleased=no
if has_heading Unreleased < RELEASE_NOTES.md; then
    unreleased=yes
fi
raised=no
if has_heading "$old_version" < RELEASE_NOTES.md \
        && ! git show "$base:RELEASE_NOTES.md" 2>/dev/null | has_heading "$old_version"; then
    raised=yes
fi
heading=
if [ "$unreleased" = yes ] && [ "$raised" = yes ]; then
    die "RELEASE_NOTES.md has both \"## Unreleased\" and \"## $old_version\", which was raised in this branch.
Move the items of \"## Unreleased\" to \"## $old_version\", remove \"## Unreleased\", and run this again."
elif [ "$unreleased" = yes ]; then
    heading=Unreleased
elif [ "$raised" = yes ]; then
    heading=$old_version
fi

# Nothing is changed before here.
printf '%s\n' "$version" > VERSION.txt
if [ "$version" = "$old_version" ]; then
    echo "VERSION.txt: $version, not changed ($reason)"
else
    echo "VERSION.txt: $old_version -> $version ($reason)"
fi

if [ -n "$heading" ]; then
    new_notes=$(mktemp)
    trap 'rm -f "$new_notes"' EXIT
    awk -v heading="$heading" -v version="$version" '
        !done && $1 == "##" && $2 "" == heading "" && NF == 2 { print "## " version; done = 1; next }
        { print }' RELEASE_NOTES.md > "$new_notes"
    cat "$new_notes" > RELEASE_NOTES.md
    echo "RELEASE_NOTES.md: \"## $heading\" -> \"## $version\""
else
    echo "RELEASE_NOTES.md: not changed, because it has no \"## Unreleased\"."
    echo "  If the change should be noted, add its items under a new heading \"## $version\"."
fi

if ! git merge-base --is-ancestor "$base" HEAD; then
    echo "WARNING: $base has commits that are not in this branch. Merge it into this branch,"
    echo "  and check that \"## $version\" is the first version in RELEASE_NOTES.md."
fi

# the same check as the CI
echo
echo "+ test/check_version_bump.sh $base"
test/check_version_bump.sh "$base"

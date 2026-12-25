#!/bin/sh
#
# test_version_scripts.sh: test bump-version.sh and test/check_version_bump.sh
# in a temporary git repository.
#
# Usage: test/test_version_scripts.sh <SourceDir>
#
# SourceDir is the source directory of librcsc, from which the two scripts are
# copied. The git repository of librcsc and the settings of git of the user are
# not used. This is run by the "version_scripts" test of CTest.
# See docs/plan/2026-12-24-00_version-check.md S11.
#
# Exit status: 0 if OK, 1 if not, 2 for a usage error, 77 if git is not found
# (skipped).

set -u

if [ $# -ne 1 ]; then
    echo "Usage: $0 <SourceDir>" >&2
    exit 2
fi
if ! git --version >/dev/null 2>&1; then
    echo "git is not found (skipped)"
    exit 77
fi
src_dir=$(cd "$1" && pwd) || exit 2

work_dir=$(mktemp -d) || exit 1
trap 'rm -rf "$work_dir"' EXIT

unset GIT_DIR GIT_WORK_TREE GIT_INDEX_FILE
export GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1
export GIT_AUTHOR_NAME=test GIT_AUTHOR_EMAIL=test@example.com
export GIT_COMMITTER_NAME=test GIT_COMMITTER_EMAIL=test@example.com

log=$work_dir/log.txt
count=0
failed=0

fail()
{
    echo "FAIL: $*"
    sed 's/^/    | /' "$log"
    failed=$((failed + 1))
}

# expect_ok NAME COMMAND...: the command succeeds
expect_ok()
{
    name=$1
    shift
    count=$((count + 1))
    if "$@" > "$log" 2>&1; then
        echo "ok: $name"
    else
        fail "$name (exit status $?)"
    fi
}

# expect_error NAME STATUS MESSAGE COMMAND...: the command fails with the exit
# status, and prints the message
expect_error()
{
    name=$1
    expected_status=$2
    message=$3
    shift 3
    count=$((count + 1))
    "$@" > "$log" 2>&1
    actual_status=$?
    if [ "$actual_status" -eq "$expected_status" ] && grep -qF -- "$message" "$log"; then
        echo "ok: $name"
    else
        fail "$name (exit status $actual_status, expected $expected_status and \"$message\")"
    fi
}

# expect_same NAME ACTUAL EXPECTED
expect_same()
{
    count=$((count + 1))
    if [ "$2" = "$3" ]; then
        echo "ok: $1"
    else
        printf 'actual:\n%s\nexpected:\n%s\n' "$2" "$3" > "$log"
        fail "$1"
    fi
}

commit()
{
    git add -A && git commit -q -m "$1" || exit 1
}

# start: go back to "develop", and make a new branch without changes
start()
{
    git checkout -q -f develop && git clean -q -f -d && git checkout -q -B work || exit 1
    mkdir -p cmake docs rcsc/geom/test_data # git clean removes the empty directories
}

headings()
{
    grep '^## ' RELEASE_NOTES.md | tr '\n' ' '
}

# The repository: the first commit has no VERSION.txt, and develop has 20261226.01.
mkdir -p "$work_dir/repo/test" "$work_dir/repo/rcsc/geom"
cd "$work_dir/repo" || exit 1
git init -q . && git checkout -q -b develop || exit 1
cp "$src_dir/bump-version.sh" . || exit 1
cp "$src_dir/test/check_version_bump.sh" test/ || exit 1
echo '// 1' > rcsc/geom/vector_2d.h
printf '# Release Notes\n\n## Unreleased\n\n- The first item\n' > RELEASE_NOTES.md
commit "no VERSION.txt"
git tag old
echo 20261226.01 > VERSION.txt
printf '# Release Notes\n\n## 20261226.01\n\n- The first item\n' > RELEASE_NOTES.md
commit "20261226.01"

# notes TEXT: add "## Unreleased" with an item
notes()
{
    printf '# Release Notes\n\n## Unreleased\n\n- %s\n\n## 20261226.01\n\n- The first item\n' "$1" > RELEASE_NOTES.md
}

echo "== check_version_bump.sh"

start
expect_ok "no change" test/check_version_bump.sh develop
expect_error "no argument" 2 "Usage:" test/check_version_bump.sh
expect_error "--format without a version" 2 "Usage:" test/check_version_bump.sh --format
expect_error "unknown commit" 2 "the commit is not found: unknown" test/check_version_bump.sh unknown

# a library file and a file that is not, in the working tree and in a commit
for file in rcsc/geom/vector_2d.h rcsc/geom/new.cpp rcsc/version.h.in rcsc/geom/new_kind.hpp \
            librcsc.pc.in librcsc-config.in cmake/librcscConfig.cmake.in; do
    start
    echo '// 2' > "$file"
    git add "$file"
    expect_error "library file, not raised: $file" 1 "the version is not raised from 20261226.01" \
                 test/check_version_bump.sh develop
done
commit "change the library"
expect_error "library file, not raised (committed)" 1 "the version is not raised" test/check_version_bump.sh develop
expect_error "library file, not raised (HEAD is given)" 1 "the version is not raised" \
             test/check_version_bump.sh develop work
start
git rm -q rcsc/geom/vector_2d.h
expect_error "library file removed, not raised" 1 "rcsc/geom/vector_2d.h" test/check_version_bump.sh develop
start
for file in rcsc/geom/test_vector_2d.cpp rcsc/geom/color_test.cpp rcsc/geom/test_data/a.conf \
            rcsc/CMakeLists.txt rcsc/geom/CMakeLists.txt rcsc/Makefile.am rcsc/geom/Makefile.am \
            rcsc/geom/LICENSE rcsc/rcsc.pro CMakeLists.txt configure.ac docs/build.md test/a.sh README.md; do
    echo 2 > "$file"
done
notes "A test"
commit "tests, build settings, and documents"
expect_ok "other files, not raised, with Unreleased" test/check_version_bump.sh develop

start
echo '// 2' > rcsc/geom/vector_2d.h
notes "A change"
echo 20261226.02 > VERSION.txt
expect_error "raised, but Unreleased remains" 1 'still has "## Unreleased"' test/check_version_bump.sh develop
printf '# Release Notes\n\n## 20261226.02\n\n- A change\n\n## 20261226.01\n\n- The first item\n' > RELEASE_NOTES.md
expect_ok "raised in the same day" test/check_version_bump.sh develop
echo 20261227.01 > VERSION.txt
expect_error "raised, but the heading is another version" 1 "has the heading of 20261226.02" \
             test/check_version_bump.sh develop
printf '# Release Notes\n\n## 20261227.01\n\n- A change\n\n## 20261226.01\n\n- The first item\n' > RELEASE_NOTES.md
expect_ok "raised in another day" test/check_version_bump.sh develop
echo 20261225.99 > VERSION.txt
expect_error "decreased" 1 "must be newer than 20261226.01" test/check_version_bump.sh develop

start
for version in 2026 20261227 2026.12.27 2026.12.27.01 2026122701 2026-12-27.01 20261227.1 20261227.001 \
               20261227.00 20261301.01 20260010.01 20261232.01 20261200.01 20270229.01 21000229.01 20270431.01; do
    echo "$version" > VERSION.txt
    expect_error "wrong version: $version" 1 "must be YYYYMMDD.NN" test/check_version_bump.sh develop
    expect_error "--format $version" 1 "must be YYYYMMDD.NN" test/check_version_bump.sh --format "$version"
done
printf '20261227.01\n20261228.01\n' > VERSION.txt
expect_error "two lines" 1 "must be YYYYMMDD.NN" test/check_version_bump.sh develop
: > VERSION.txt
expect_error "empty" 1 "not found or empty" test/check_version_bump.sh develop
for version in 20280229.01 24000229.01 20271231.99 20270809.08 20270908.09; do
    echo "$version" > VERSION.txt
    expect_ok "right version: $version" test/check_version_bump.sh develop
    expect_ok "--format $version" test/check_version_bump.sh --format "$version"
done

start
echo '// 2' > rcsc/geom/vector_2d.h
expect_ok "BASE has no VERSION.txt" test/check_version_bump.sh old

# Two branches are raised to the same version. The first one is merged.
start
echo '// first' > rcsc/geom/first.h
echo 20261226.02 > VERSION.txt
printf '# Release Notes\n\n## 20261226.02\n\n- First\n\n## 20261226.01\n\n- The first item\n' > RELEASE_NOTES.md
commit "first"
git branch -f first
start
echo '// second' > rcsc/geom/second.h
echo 20261226.02 > VERSION.txt
commit "second"
git checkout -q -B merged first && git merge -q -m "merge" work || exit 1
expect_error "two branches of the same version (merged)" 1 "the version is not raised from 20261226.02" \
             test/check_version_bump.sh "HEAD^1"
git checkout -q work
expect_error "two branches of the same version (not merged)" 1 "must be newer than 20261226.02" \
             test/check_version_bump.sh first

# BASE has a newer version and library changes made after the branch left it
start
echo 2 > README.md
commit "a document"
expect_ok "the changes of BASE are not those of the branch" test/check_version_bump.sh first

echo "== bump-version.sh"

# expect_bump NAME VERSION HEADINGS [OPTIONS...]
expect_bump()
{
    bump_name=$1
    bump_version=$2
    bump_headings=$3
    shift 3
    expect_ok "$bump_name" ./bump-version.sh "$@"
    expect_same "$bump_name: VERSION.txt" "$(cat VERSION.txt)" "$bump_version"
    expect_same "$bump_name: headings" "$(headings)" "$bump_headings"
}

start
echo '// 2' > rcsc/geom/vector_2d.h
notes "A change"
commit "change the library"
expect_bump "the given date" 20270105.01 "## 20270105.01 ## 20261226.01 " --base develop --date 2027-01-05
expect_same "only the two files are changed" "$(git status --porcelain | tr '\n' ' ')" \
            " M RELEASE_NOTES.md  M VERSION.txt "
expect_same "only the heading is changed" "$(git diff --numstat RELEASE_NOTES.md | cut -f 1,2 | tr '\t' ' ')" "1 1"
expect_bump "again on another date" 20270106.01 "## 20270106.01 ## 20261226.01 " --base develop --date 2027-01-06
commit "raise the version"
expect_bump "again after a commit" 20270107.01 "## 20270107.01 ## 20261226.01 " --base develop --date 2027-01-07
expect_bump "again on the same date" 20270107.01 "## 20270107.01 ## 20261226.01 " --base develop --date 2027-01-07

start
notes "A change"
expect_bump "the same date as BASE" 20261226.02 "## 20261226.02 ## 20261226.01 " --base develop --date 2026-12-26
expect_bump "the same date as BASE, again" 20261226.02 "## 20261226.02 ## 20261226.01 " --base develop --date 2026-12-26
start
notes "A change"
expect_bump "a date before BASE" 20261226.02 "## 20261226.02 ## 20261226.01 " --base develop --date 2026-12-01

# After raising the version, another branch of the same version is merged. The
# items of this branch are moved to "## Unreleased" in the merge (docs/versioning.md).
start
echo '// second' > rcsc/geom/second.h
git merge -q --no-edit first || exit 1
printf '# Release Notes\n\n## Unreleased\n\n- Second\n\n## 20261226.02\n\n- First\n\n## 20261226.01\n\n- The first item\n' \
       > RELEASE_NOTES.md
commit "second"
expect_bump "another branch of the same version is merged" 20261226.03 \
            "## 20261226.03 ## 20261226.02 ## 20261226.01 " --base first --date 2026-12-26

# next_number VERSION EXPECTED: the version of BASE is VERSION
next_number()
{
    git checkout -q -f develop && git checkout -q -B next-base || exit 1
    echo "$1" > VERSION.txt
    commit "$1"
    expect_ok "the next number of $1" ./bump-version.sh --base next-base --date 2026-12-31
    expect_same "the next number of $1: VERSION.txt" "$(cat VERSION.txt)" "$2"
    git checkout -q -f next-base
}
next_number 20261231.07 20261231.08
next_number 20261231.08 20261231.09
next_number 20261231.09 20261231.10
next_number 20261231.98 20261231.99
next_number 20270809.01 20270809.02
git checkout -q -f develop && git checkout -q -B next-base || exit 1
echo 20261231.99 > VERSION.txt
commit "20261231.99"
expect_error "no more number in the day" 1 "the last version of the day: 20261231.99" \
             ./bump-version.sh --base next-base --date 2026-12-31
expect_ok "the next day of 20261231.99" ./bump-version.sh --base next-base --date 2027-01-01
expect_same "the next day of 20261231.99: VERSION.txt" "$(cat VERSION.txt)" 20270101.01

start
echo '// 2' > rcsc/geom/vector_2d.h
expect_bump "no Unreleased" 20270105.01 "## 20261226.01 " --base develop --date 2027-01-05
expect_ok "no Unreleased: the notes are not changed" git diff --quiet RELEASE_NOTES.md

# VERSION.txt is added in the branch
git checkout -q -f -B work old || exit 1
echo 20261225.01 > VERSION.txt
commit "add VERSION.txt"
expect_bump "BASE has no VERSION.txt" 20261227.01 "## 20261227.01 " --base old --date 2026-12-27
git checkout -q -f work
before=$(date +%Y%m%d).01
expect_ok "today" ./bump-version.sh --base old
after=$(date +%Y%m%d).01
version=$(cat VERSION.txt)
if [ "$version" != "$before" ]; then
    before=$after # the date was changed during the test
fi
expect_same "today: VERSION.txt" "$version" "$before"
expect_same "today: headings" "$(headings)" "## $version "

start
printf '# Release Notes\n\n## Unreleased\n\n- New\n\n## 20270105.01\n\n- A change\n\n## 20261226.01\n\n- The first item\n' \
       > RELEASE_NOTES.md
echo 20270105.01 > VERSION.txt
commit "Unreleased is added after the version is raised"
expect_error "Unreleased and the raised version" 1 'has both "## Unreleased" and "## 20270105.01"' \
             ./bump-version.sh --base develop --date 2027-01-06
expect_ok "Unreleased and the raised version: nothing is changed" git diff --quiet

start
notes "A change"
expect_error "not a date" 1 "not a date: 2027-02-29" ./bump-version.sh --base develop --date 2027-02-29
expect_error "wrong format of the date" 1 "must be YYYY-MM-DD" ./bump-version.sh --base develop --date 20270105
expect_error "unknown base" 1 "the base branch is not found: unknown" ./bump-version.sh --base unknown
expect_error "no origin/develop" 1 "the base branch is not found: origin/develop" ./bump-version.sh
expect_error "unknown option" 1 "unknown option: --foo" ./bump-version.sh --foo
expect_ok "help" ./bump-version.sh --help
expect_same "VERSION.txt is not changed by the errors" "$(cat VERSION.txt)" "20261226.01"

echo
if [ "$failed" -eq 0 ]; then
    echo "OK: $count checks passed"
    exit 0
fi
echo "FAIL: $failed of $count checks failed"
exit 1

# Versioning of librcsc

This document describes how the version of librcsc is decided and raised.
To check the version from a program using librcsc, see [Checking the version](build.md#checking-the-version) in `docs/build.md`.

## The version

librcsc has no official releases. The version is `YYYYMMDD.NN`: a date, and the number of the version in the day.
The number has two digits and starts from `01` every day, e.g. `20270105.01` and `20270105.02` are the first and the second
versions of 2027-01-05. The version is raised whenever a change of the library is merged,
so a program can require "librcsc of this change or later" by the version.

- The version is written only in [VERSION.txt](../VERSION.txt). CMake and `configure` read it,
  and stop if the format is wrong. Do not write the version in other files.
- The date is the day when the version was raised, so it can be a little earlier than the day of the merge.
- The integer `YYYYMMDDNN` (e.g. `2027010501`) of `RCSC_VERSION_NUMBER` is made only by removing the dot.
- The changes of each version are written in [RELEASE_NOTES.md](../RELEASE_NOTES.md).
- The SOVERSION of `librcsc.so` is not related to the version (see [SOVERSION](#soversion)).

## SOVERSION

The SOVERSION of `librcsc.so` (e.g. `20` of `librcsc.so.20`) is the version of the protocol of rcssserver.
It is changed only for a new version of the protocol, not for the changes of librcsc.

- The ABI of librcsc can change between the versions of librcsc without changing the SOVERSION
  (e.g. the size of a class). After installing a new librcsc, rebuild the programs that use it.
- The dynamic linker does not distinguish two librcsc of the same SOVERSION. A program can load another librcsc,
  e.g. an old one in `LD_LIBRARY_PATH` (see [LD_LIBRARY_PATH](build.md#ld_library_path) in `docs/build.md`).
  The program can detect it by `rcsc::check_library_version()`
  (see [Checking the version](build.md#checking-the-version) in `docs/build.md`).
- To change it, change `LIBRCSC_SOVERSION` in `CMakeLists.txt` and `-version-info` in `rcsc/Makefile.am` together.
  `-version-info` is `<SOVERSION>:0:0`, so that libtool makes `librcsc.so.<SOVERSION>.0.0` as CMake does.

## When to raise the version

Raise the version once in every pull request that changes the library, just before making the pull request.
A pull request that changes only the tests, the build settings, the tools, or the documents does not need it.

The CI takes these files as the library (`is_library_file` in `test/check_version_bump.sh`):

- the files in `rcsc/`, except
  - the tests (`test_*.cpp`, `*_test.cpp`) and their data (`test/`, `test_data/`)
  - the build settings (`CMakeLists.txt`, `Makefile.am`)
  - the files not used by the build (`*.txt`, `*.pro`, `LICENSE`)
- `librcsc.pc.in`, `librcsc-config.in`, and `cmake/librcscConfig.cmake.in`

If another change affects the programs using librcsc, raise the version too, though the CI does not require it
(e.g. a header file that was not installed is added to `CMakeLists.txt` and `Makefile.am`).

## How to raise the version

1. While you are working, add the items of the changes under `## Unreleased` in `RELEASE_NOTES.md`.
   If there is no such heading, add it above the heading of the latest version.
2. Before making the pull request, merge `develop` into the branch if it has new commits, and run:
   ```
   git fetch origin
   ./bump-version.sh
   ```
   It writes the new version in `VERSION.txt`, changes the heading `## Unreleased` to the new version,
   and runs the same check as the CI. It does not commit the changes.
3. Check the changes by `git diff`, and commit `VERSION.txt` and `RELEASE_NOTES.md`.

- The new version is the first version of today (e.g. `20270105.01`). If the version of `develop` was made today,
  it is the next number (e.g. `20270105.02` after `20270105.01`).
- If you change the library after raising the version, add the items under the heading of the version raised in the branch
  (do not add `## Unreleased` again). The version does not have to be raised again,
  but `./bump-version.sh` can be run again to update the date.
- If another pull request of the same or a later version is merged before yours, merge `develop` into the branch.
  In the merge, move the items of your branch to `## Unreleased` above the versions of `develop` in `RELEASE_NOTES.md`,
  and take `VERSION.txt` of `develop`. Then run `./bump-version.sh` again.
- See `./bump-version.sh --help` for the options.

## The check of the CI

For the pull requests, and for the pushes to `master` and `develop`, the CI runs `test/check_version_bump.sh`. It fails if:

- the version is not `YYYYMMDD.NN` (e.g. a date that is not in the calendar)
- the library is changed, but the version is not raised
- the version is changed, but it is not newer than the version before the merge
- the version is raised, but `RELEASE_NOTES.md` still has `## Unreleased`, or has the heading of another new version

The check is skipped when the CI is run manually (e.g. for a branch in progress).
To run the same check in your branch (the changes not committed are also checked):

```
git fetch origin
test/check_version_bump.sh origin/develop
```

If two pull requests are raised to the same version, git does not report a conflict in `VERSION.txt`,
and the check of the second one may have passed before the first one is merged.
In that case, the check of the push to `develop` fails after the merge. Raise the version by another pull request.

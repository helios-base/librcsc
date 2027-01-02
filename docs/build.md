# Building librcsc

This document describes how to build, test, and install librcsc in detail, and how to use it from other programs.
For a quick start, see [README.md](../README.md).

- [Requirements](#requirements)
- [Installing the dependencies on Ubuntu](#installing-the-dependencies-on-ubuntu)
- [Building with CMake (recommended)](#building-with-cmake-recommended)
- [Running the tests](#running-the-tests)
- [Building with Autotools](#building-with-autotools)
- [Using librcsc in other programs](#using-librcsc-in-other-programs)
- [Generating the API documents](#generating-the-api-documents)
- [Notes](#notes)

## Requirements

| Software | Version | Note |
|---|---|---|
| C++ compiler | C++20 | GCC or Clang. librcsc is compiled with `-std=c++20` (without the GNU extensions) by both builds |
| CMake | 3.16 or later | for the CMake build (recommended) |
| Autoconf / Automake / Libtool | | for the Autotools build |
| Boost | 1.70 or later | only the headers are used (the Boost.System library is not needed) |
| zlib | | optional; needed to read and write the gzipped files (e.g. `.rcg.gz`), and to compress the heatmaps written by `rcsc::Heatmap` and read the compressed ones |
| libdeflate | | optional; decompresses the gzipped files (e.g. `.rcg.gz`) read by `rcsc::gzread_file()` a few times faster than zlib. zlib is still used for writing them, for the streams (`rcsc::gzifstream`), and for a broken file |
| pkg-config | | to find CppUnit; also needed to run `./bootstrap` of the Autotools build |
| CppUnit | 1.12 or later | optional; for the unit tests |
| Doxygen / Graphviz | | optional; for the API documents |

The installed header files of librcsc do not include the Boost headers,
so the programs using librcsc do not need Boost unless they use it themselves
(the `installed_headers` test and `./cmake-helper.sh check-headers` check it).
The installed header files require C++20, so the programs using librcsc have to be compiled with C++20
(see [Using librcsc in other programs](#using-librcsc-in-other-programs)).

librcsc is tested by GitHub Actions on Ubuntu 24.04 (GCC 13.3, CMake 3.31, Boost 1.83)
and Ubuntu 26.04 (GCC 15.2, CMake 4.5, Boost 1.90) with both CMake and Autotools.
The CMake build is also tested with Clang 18 on Ubuntu 24.04.

## Installing the dependencies on Ubuntu

The following commands are for Ubuntu 24.04 and 26.04.

```
sudo apt update
sudo apt install build-essential cmake pkg-config libboost-dev zlib1g-dev
sudo apt install libdeflate-dev                 # optional: decompresses gzip files faster
sudo apt install libcppunit-dev                 # for the unit tests
sudo apt install autoconf automake libtool      # for the Autotools build
sudo apt install doxygen graphviz               # for the API documents
```

To build with Clang, install it, and set `CXX` when librcsc is configured.
For CMake, use a new build directory, because the compiler of a configured directory is not changed.

```
sudo apt install clang
CXX=clang++ BUILD_DIR=build-clang ./cmake-helper.sh build    # CMake
CXX=clang++ ./configure                                      # Autotools
```

Clang uses the libstdc++ of the newest GCC found in `/usr/lib/gcc/x86_64-linux-gnu/`
(`clang++ -v` shows it as `Selected GCC installation`).
On Ubuntu 24.04, Clang 18 may select GCC 14, whose libstdc++ is not installed with Clang.
If the linking fails with `cannot find -lstdc++`, install it (`sudo apt install libstdc++-14-dev`).
In the Autotools build, Clang warns `argument unused during compilation: '-pthread'` once when libtool links `librcsc.so`
(libtool links it with `-nostdlib`). It is harmless: the library is linked with the same libraries as GCC.

## Building with CMake (recommended)

### cmake-helper.sh

`cmake-helper.sh` in the top directory runs the frequently used CMake commands.
It prints each command before running it, so you can also learn the actual cmake commands.
It can be run from any directory; it always works in the top directory of librcsc.

```
./cmake-helper.sh build        # configure (if needed) and build
./cmake-helper.sh test         # build and run the tests
./cmake-helper.sh install      # build and install (into ~/.local by default)
./cmake-helper.sh uninstall    # remove the installed files
./cmake-helper.sh help         # show the usage
```

All the commands:

| Command | What it does | The main cmake command |
|---|---|---|
| `configure` | (re)configure the build directory | `cmake -S . -B build` |
| `build` | configure (if needed) and build | `cmake --build build --parallel JOBS` |
| `test` | build and run the tests | `cd build && ctest --output-on-failure` |
| `install [--prefix DIR]` | build and install | `cmake --install build [--prefix DIR]` |
| `uninstall` | remove the files installed from the build directory | `cmake --build build --target uninstall` |
| `check-headers PREFIX` | check that each header file installed in `PREFIX` can be compiled alone, and that none of them includes the Boost headers (also for librcsc installed by Autotools) | `cmake -S test/installed_headers -B build/check-headers -DLIBRCSC_PREFIX=PREFIX` and `cmake --build build/check-headers` |
| `check-tools PREFIX` | check that the tools installed in `PREFIX` run without `LD_LIBRARY_PATH` (also for librcsc installed by Autotools) | `cmake -DPREFIX=PREFIX -P test/CheckInstalledTools.cmake` |
| `check-version PREFIX` | check that the version of librcsc installed in `PREFIX` is the one in `VERSION.txt` (also for librcsc installed by Autotools) | (none; it runs `test/check_installed_version.sh PREFIX .`) |
| `doc` | configure (if needed) and generate the API documents in `build/doc` (see [Generating the API documents](#generating-the-api-documents)) | `cmake --build build --target doc` |
| `clean` | remove the build directory | `rm -rf build` |
| `help` | show the usage | |

`install` without `--prefix` shows the installation directory saved in the build directory before installing.

Environment variables:

- `BUILD_DIR`: the build directory (default: `build`).
- `CMAKE_ARGS`: additional options for configure. Configure is run again when it is set. For example:
  ```
  CMAKE_ARGS="-DCMAKE_BUILD_TYPE=Debug" ./cmake-helper.sh build
  ```
- `JOBS`: the number of parallel build jobs (default: the number of CPUs).

`clean` removes the build directory only if it contains `CMakeCache.txt`.

### Using cmake directly

```
cmake -S . -B build
cmake --build build --parallel
cmake --install build
```

The library is created as `build/rcsc/librcsc.so`, and the tools in `build/src`.

Configure options (`cmake -S . -B build -D<option>=<value>`):

| Option | Default | Description |
|---|---|---|
| `CMAKE_INSTALL_PREFIX` | `~/.local` | the installation directory |
| `CMAKE_BUILD_TYPE` | `Release` | the build type (`Release`, `Debug`, `RelWithDebInfo`, ...) |
| `BUILD_TESTING` | `ON` | build the tests (see [Running the tests](#running-the-tests)) |
| `CMAKE_PREFIX_PATH` | | the directories where the dependencies (e.g. Boost) are searched, if they are not in the standard locations |
| `ENABLE_LIBDEFLATE` | `ON` | use libdeflate to decompress gzip files, if it is found. `OFF` uses only zlib |
| `LIBRCSC_BUILD_EXAMPLES` | `OFF` | build the example programs (see [Example programs](#example-programs)) |

The configure output shows the main settings:

```
-- Build settings:
--   BUILD_TYPE=Release
--   INSTALL_PREFIX=/home/user/.local
--   BUILD_TESTING=ON (unit tests: ON)
--   LIBRCSC_BUILD_EXAMPLES=OFF
--   libdeflate: /usr/lib/x86_64-linux-gnu/libdeflate.so (gzip files are decompressed with libdeflate)
```

The flags given by `CMAKE_CXX_FLAGS` are used in addition to the warning options (`-W -Wall`).

### Installing and uninstalling

`cmake --install build` (or `./cmake-helper.sh install`) installs the following files into `PREFIX` (`~/.local` by default):

- `PREFIX/lib/librcsc.so` and `librcsc.so.20*`: the library
- `PREFIX/include/rcsc/`: the header files
- `PREFIX/bin/`: the tools (`rcg2csv`, `rcg2txt`, `rcgrenameteam`, `rcgresultprinter`, `rcgreverse`, `rcgvalidator`, `rcgverconv`, `rcgversion`,
  `rclmscheduler`, `rclmtableprinter`) and the scripts `librcsc-config` and `librcscenv`
  (see [Using librcsc in other programs](#using-librcsc-in-other-programs))
- `PREFIX/lib/pkgconfig/librcsc.pc`: the pkg-config file
- `PREFIX/lib/cmake/librcsc/`: the CMake package configuration files (CMake build only)

`lib` is `CMAKE_INSTALL_LIBDIR` of GNUInstallDirs (e.g. `lib/x86_64-linux-gnu` for the prefix `/usr` on Debian and Ubuntu).
The installed tools record the relative path to the library (RPATH `$ORIGIN/../lib`),
so `LD_LIBRARY_PATH` is not needed to run them, even if the prefix is changed by `--prefix` at the installation.

If `PREFIX` is a system directory (e.g. `/usr/local`), run `sudo ldconfig` after the first installation,
so that the other programs find librcsc without `LD_LIBRARY_PATH` (the tools of librcsc do not need it).

The default installation directory was `~/local` before. A build directory configured before keeps it in the cache.
To move to `~/.local`, uninstall the files with that build directory, and create the build directory again:

```
./cmake-helper.sh uninstall    # remove the files installed into ~/local
./cmake-helper.sh clean
./cmake-helper.sh install      # install into ~/.local
```

Alternatively, give the installation directory explicitly by `-DCMAKE_INSTALL_PREFIX=$HOME/.local`.
If librcsc was installed into `~/local` by Autotools, remove it by `make uninstall` in that source tree, or remove the files directly.
Note that the Autotools build of soccerwindow2 searches `~/local` before `~/.local`.
Also remove `~/local/lib` from `LD_LIBRARY_PATH` (e.g. in `~/.bashrc`) if it is set:
`LD_LIBRARY_PATH` is searched before the library path recorded in the programs (RUNPATH),
so an old `librcsc.so` left in `~/local/lib` would be used instead of the new one in `~/.local/lib`.

To uninstall, run the `uninstall` target (or `./cmake-helper.sh uninstall`):

```
cmake --build build --target uninstall
```

It removes the files listed in `install_manifest.txt`, which is created in the build directory by the install,
and the directories `PREFIX/include/rcsc` and `PREFIX/lib/cmake/librcsc` if they become empty.
The other directories (e.g. `PREFIX/bin` and `PREFIX/lib`) are not removed.
Run it with the same build directory that was used for the install.

## Running the tests

```
./cmake-helper.sh test                     # CMake
cd build && ctest --output-on-failure      # CMake (ctest --test-dir build ... with CMake 3.20 or later)
```

The tests of the CMake build are:

| Test | What it checks |
|---|---|
| `run_test_vector_2d`, `run_test_matrix_2d`, `run_test_segment_2d`, `run_test_triangle_2d`, `run_test_rect_2d`, `run_test_polygon_2d`, `run_test_voronoi_diagram`, `run_test_convex_hull`, `rundom_convex_hull` | the unit tests of `rcsc/geom` (CppUnit) |
| `test_clang_parser` | the unit test of `rcsc/clang` (CppUnit) |
| `run_test_rcg_types` | the unit test of the data types of `rcsc/rcg` (e.g. the output of `rcsc::rcg::PlayerTypeT`, and the default values of the parameters) (CppUnit) |
| `run_test_rcg_parser` | the unit test of the rcg parsers of `rcsc/rcg`, on the first records of real game logs in `rcsc/rcg/test_data` (CppUnit) |
| `run_test_rcg_line_parser` | the unit test of parsing the lines of a game log in parallel in `rcsc/rcg` (CppUnit) |
| `run_test_rcg_byteorder` | the unit test of the byte order of the binary game logs (v1-v3) in `rcsc/rcg`: the conversion functions of `rcsc/rcg/detail/byteorder.h` (not installed), and the conversions of `rcsc/rcg/util.h` on bytes written by hand (CppUnit) |
| `run_test_game_time` | the unit test of the comparison operators of `rcsc::GameTime` (`rcsc/game_time.h`) in `rcsc/time` (CppUnit) |
| `run_test_gzread_file` | the unit test of `rcsc::gzread_file()` in `rcsc/gz` (e.g. gzip files of more than one member, truncated gzip files, and a directory) (CppUnit) |
| `run_test_gzfstream` | the unit test of `rcsc::gzofstream` and `rcsc::gzifstream` in `rcsc/gz` (e.g. the result of `close()`) (CppUnit) |
| `run_test_param_map` | the unit test of the options of `rcsc::ParamMap` in `rcsc/param` (e.g. the same option given more than once) (CppUnit) |
| `run_test_color_provider` | the unit test of `rcsc::GradationColorProvider` and `rcsc::RGBColor` in `rcsc/color` (e.g. the colors of the values out of [0.0, 1.0] and NaN). The sources of `rcsc/color` are compiled into the test with `_GLIBCXX_ASSERTIONS`, so that reading out of the colors stops the test (CppUnit) |
| `run_test_message_splitter` | the unit test of splitting the messages of TCP at the null characters in `rcsc/net` (`rcsc/net/detail/message_splitter.h`, not installed): the bytes split at any position, empty messages, newlines, the limit of the length of a message, and the CPU time for a long message given one byte at a time (CppUnit) |
| `run_test_server_param` | the unit test of `rcsc::ServerParam` and `rcsc::rcg::ServerParamT` in `rcsc/common` (CppUnit) |
| `run_test_heatmap` | the unit test of `rcsc::Heatmap` in `rcsc/common` (e.g. the values restored from the written text, the range in the header, the grid of a limited area, the index numbers of the cells, the text made by Python, and broken text) (CppUnit) |
| `run_test_logger` | the unit test of the heatmaps written by `rcsc::Logger::addHeatmap()` in `rcsc/common`, with a file in the temporary directory (CppUnit) |
| `run_test_online_client` | the unit test of `rcsc::OnlineClient` in `rcsc/common`, with UDP sockets on 127.0.0.1 as the server: the destination of the messages (the initial port and the dedicated port of the server), the loop of `run()` with an agent that records the calls of its event handlers (e.g. the arguments of the timeouts, the messages that arrive before and during the wait, the messages read in the handlers, and the CPU time of the wait), the UDP socket of the client (the flags of the descriptor, an IPv6 address that is refused, and the compressed messages, with zlib only), the failures of the constructors of `rcsc::UDPSocket` (e.g. a null host name and a port that is already used), and the wait by `poll()` (e.g. a descriptor that is not open, or is 1024 or more) (CppUnit) |
| `run_test_online_client_signal` | `rcsc::OnlineClient::run()` interrupted by SIGINT, in child processes, with a UDP or TCP socket on 127.0.0.1 as the server: a signal handler that sends `(bye)` and calls `std::exit()` in the handler (as the agents of helios-base and helios), and a signal handler that only returns (without CppUnit) |
| `run_test_online_client_tcp` | the unit test of the TCP connection of `rcsc::OnlineClient` in `rcsc/common`, with a TCP socket on 127.0.0.1 as the server: the messages split or joined in any way, empty and long messages, the limits of the messages and the commands, the end of the connection (closed or reset by the server, also before the agent reads the messages or after it sends `(bye)`), no `SIGPIPE`, a refused connection, the time limit of the connection, a wrong port number or host name, the compression, the newlines in the commands, and the names of the transports. The rules when a command cannot be written or only a part of it is, the limit of the reads, and a command sent in the middle of another (e.g. `(bye)` sent by a signal handler) are tested with a pair of connected sockets (`rcsc/net/detail/tcp_connection.h`, not installed) (CppUnit) |
| `run_test_formation` | the unit test of `rcsc/formation` (e.g. the copy of `rcsc::FormationData`, the position pairs read from the formation files in `rcsc/formation/test_data`, and the text formation files with CRLF line endings, written in the temporary directory and removed) (CppUnit) |
| `run_test_coach_visual_sensor` | the unit test of the visual messages read by `rcsc::CoachVisualSensor` in `rcsc/coach` (CppUnit) |
| `run_test_coach_world_state` | the unit test of the players held by `rcsc::CoachWorldState` in `rcsc/coach`, made from the display data of rcg (CppUnit) |
| `run_test_coach_debug_client` | the unit test of the shapes written by `rcsc::CoachDebugClient` in `rcsc/coach`, with a UDP socket on 127.0.0.1 as the debug server (CppUnit) |
| `run_test_player_predicate` | the unit test of the player predicates of `rcsc/player` given by reference (e.g. the composite predicates of temporary objects). It also checks at compile time that a pointer to a predicate (a raw pointer or `std::shared_ptr`) is not accepted (CppUnit) |
| `run_test_debug_client` | the unit test of the shapes and the heatmaps written by `rcsc::DebugClient` in `rcsc/player` (e.g. the order of the messages, and the largest message), with a UDP socket on 127.0.0.1 as the debug server, and a file in the temporary directory (CppUnit) |
| `run_test_player_agent` | the unit test of the objects owned by `rcsc::PlayerAgent` and `rcsc::ActionEffector` in `rcsc/player` and given by `std::unique_ptr` (the actions and their copies, the intention, the say messages and the parsers), and of the deprecated forms taking a raw pointer (CppUnit) |
| `run_test_world_model_players` | the unit test of the players held by `rcsc::WorldModel` in `rcsc/player` after the see, hear, and fullstate messages: which remembered player each seen or heard player is, the limit of the number of the players, and the order of the messages. The scenes are written in strings (`rcsc/player/detail/test_player_scene.h`, not installed) (CppUnit) |
| `run_test_player_matcher` | the unit test of `rcsc::PlayerMatcherDefault` in `rcsc/player`, which decides the pairs of the seen or heard players and the remembered players, with the players made by hand (e.g. the limits of the distance, the same distances, and the invalid positions), of `rcsc::PlayerMatcher::Assignment`, which refuses the illegal pairs, and of the matchers set by `rcsc::WorldModel::setPlayerMatcher()` (e.g. the example in the comment of `rcsc::PlayerMatcher`, the illegal pairs, and the exceptions) (CppUnit) |
| `run_test_coach_agent` | the unit test of `rcsc::CoachAgent` in `rcsc/coach`: no decision and no command by the timeout before the reply to the init command, with a UDP socket on 127.0.0.1 as the server, and the option `--transport` (the default `udp`, a connection by `tcp` and `TCP` to a TCP socket on 127.0.0.1, an unknown value that fails `init()`, and a message longer than 8192 bytes given to the parser of the agent) (CppUnit) |
| `install` | installs librcsc into `test-install` in the build directory, for the following tests |
| `installed_headers` | each installed header file can be compiled alone (e.g. no header file that it includes is missing in the installation), and none of them includes the Boost headers |
| `find_package` | a CMake project can use the installed librcsc by `find_package(librcsc CONFIG)` and `librcsc::rcsc`, and a version newer than the installed one is not found. Its program is run without `LD_LIBRARY_PATH`, and checks that it loads the installed librcsc (the file found by `find_package()`), not another librcsc of any version |
| `installed_tools` | the installed tools run without `LD_LIBRARY_PATH` and use librcsc in the same installation (the recorded library path) |
| `installed_version` | the version of the installed librcsc is the one in `VERSION.txt`: the macros of `rcsc/version.h`, `rcsc::version()`, `librcsc-config`, and pkg-config. `rcsc::check_library_version()` returns true with the installed librcsc, and false with a fake librcsc of another version and the same SOVERSION in `LD_LIBRARY_PATH` (only for an ELF `librcsc.so`, with `readelf`) |
| `version_scripts` | `bump-version.sh` and `test/check_version_bump.sh`, which raise and check the version (see [versioning.md](versioning.md)), in a temporary git repository (skipped without git) |

- The unit tests need CppUnit, which is found by pkg-config.
  Without CppUnit, they are not built (the configure output shows `unit tests: OFF`), and the other tests are run.
- The unit tests are run with `LD_LIBRARY_PATH` set to the library directory in the build tree,
  so they test the built librcsc even if `LD_LIBRARY_PATH` contains an installed librcsc (e.g. `~/.local/lib`).
  The tests of the installation (`find_package`, `installed_tools` and `installed_version`) run their programs without `LD_LIBRARY_PATH`.
- The tests that use UDP or TCP sockets connect only to 127.0.0.1, and use the ports chosen by the system, so they can be run in parallel (e.g. `make check -j`).
  The tests of the connection to rcssserver (`run_test_online_client`, `run_test_online_client_signal`, `run_test_online_client_tcp` and `run_test_coach_agent`)
  stop themselves by `alarm()` after 120 seconds if they hang, and CTest stops them after 180 seconds.
  `run_test_online_client_tcp` takes about 5 seconds, the time limit of the connection.
  `run_test_message_splitter`, `run_test_world_model_players` and `run_test_player_matcher` also stop themselves by `alarm()` after 120 seconds, and CTest stops the latter two after 180 seconds.
- The `install` test does not change `install_manifest.txt` of your installation, so the `uninstall` target still works for it.
- `-DBUILD_TESTING=OFF` disables all the tests.

To check librcsc installed anywhere (e.g. by Autotools), run:

```
./cmake-helper.sh check-headers ~/.local    # each header file can be compiled alone, and includes no Boost header
./cmake-helper.sh check-tools ~/.local      # the tools run without LD_LIBRARY_PATH
./cmake-helper.sh check-version ~/.local    # the version is the one in VERSION.txt
```

To check that librcsc is compiled with C++20 without the GNU extensions (the last `-std=` option is `-std=c++20`),
give the build directory after configuring librcsc (the CI runs it for both builds):

```
test/check_cxx_standard.sh build    # CMake (the flags.make files of librcsc)
test/check_cxx_standard.sh .        # Autotools, after ./configure (CXX and CXXFLAGS of Makefile)
```

To check that `config.h` defines the `HAVE_` macros used by the sources (the CI runs it for both builds),
give the source directory and one or more `config.h` after configuring librcsc.
It lists the macros used in `rcsc/` and `src/` with whether each `config.h` defines them,
and fails if one is not defined, except the optional features `HAVE_LIBZ` and `HAVE_LIBDEFLATE`.
Given the `config.h` of both builds, it shows that they define the same macros used by the sources:

```
test/check_config_macros.sh . build/config.h             # CMake
test/check_config_macros.sh . config.h                   # Autotools, after ./configure
test/check_config_macros.sh . build/config.h config.h    # both
```

To check what `librcsc.so` contains (the CI runs it for both builds), give the library and the source directory after building librcsc.
It fails if the library exports a symbol of the bundled simdjson (`nm -D`),
or if a stripped copy of it contains the path of the source directory (`__FILE__` must not be an absolute path; see the note below):

```
test/check_library_contents.sh build/rcsc/librcsc.so .    # CMake
test/check_library_contents.sh rcsc/.libs/librcsc.so .    # Autotools, after make
```

`__FILE__` in librcsc is the path from the directory of each library (e.g. `convex_hull.cpp`) in both builds.
The CMake build gives `-fmacro-prefix-map` (GCC 8 or later, Clang 10 or later) for it,
so that `librcsc.so` and the tools do not contain the path of the machine where they were built.
The debug information (`-g`) still has the absolute paths, so a debugger finds the sources.

The Autotools build runs the same unit tests by `make check`, if it is configured with `--enable-unit-test`
(see [Building with Autotools](#building-with-autotools)).

### Measuring and comparing the rcg parser

The following tools are for the development of the rcg parser.
They need real game logs, so they are not run by the tests, and they are not installed.

- `rcg_parser_bench` (built in `src/` by both builds) measures the time to load game logs:

  ```
  env -u LD_LIBRARY_PATH build/src/rcg_parser_bench -n 5 game1.rcg.gz game2.rcg 2>/dev/null
  ```

  It prints the path of the loaded librcsc first.
  `-t <Threads>` gives the upper limit of the number of the threads that parse the lines (`rcsc::rcg::Parser::setMaxThreads()`);
  `-t 1` measures the parsing without threads.
  If `LD_LIBRARY_PATH` contains an installed librcsc (e.g. a debug build), it is measured instead of the built one,
  so run the program with `env -u LD_LIBRARY_PATH` as above.
- `test/compare_rcg_output.sh` checks that two builds of librcsc read the same data from game logs.
  `rcgverconv` of each build converts each game log into two other text formats and the binary formats v3 and v2,
  and the outputs are compared. The outputs of v3 and v2 are also converted back into v6 by the same build and compared:

  ```
  test/compare_rcg_output.sh ~/librcsc-old/bin build/src game1.rcg.gz game2.rcg
  ```

  The arguments are the directories that have `rcgverconv` (the bin directory of an installation, or `src/` of a CMake build tree).

## Building with Autotools

```
./bootstrap
./configure --prefix=$HOME/.local
make
make install
```

- `./bootstrap` needs Autoconf, Automake, Libtool, and pkg-config.
- The default installation directory of `configure` is `/usr/local` (`sudo make install` is needed).
  Use `--prefix=$HOME/.local` to install librcsc into the same directory as the CMake build.
- The installed files are the same as the CMake build, except that the CMake package configuration files (`PREFIX/lib/cmake/librcsc/`)
  are not installed and the libtool library file (`PREFIX/lib/librcsc.la`) is installed.
  Therefore, a CMake project cannot find librcsc installed by Autotools with `find_package(librcsc CONFIG)`.
- The default compiler options are `-g -O2` (the CMake build uses `-O3 -DNDEBUG` in the `Release` build type).
- libtool records the absolute path of the library directory (`PREFIX/lib`) in the installed tools (RPATH),
  so `LD_LIBRARY_PATH` is not needed to run them (unlike the relative path of the CMake build, the tools do not work if the installation is moved).
  However, libtool does not record it for a system directory (e.g. `/usr/local/lib` and `/usr/lib`).
  After installing librcsc into such a directory (e.g. `sudo make install` with the default prefix), run `sudo ldconfig`.

Configure options:

| Option | Description |
|---|---|
| `--prefix=DIR` | the installation directory (default: `/usr/local`) |
| `--enable-unit-test` | build the unit tests for `make check` (CppUnit is needed) |
| `--without-libdeflate` | do not use libdeflate to decompress gzip files (default: use it if it is found). `--with-libdeflate` makes it an error if libdeflate is not found |
| `--enable-debug` | define `DEBUG` in the preprocessor |
| `--enable-example` | build the example programs in `example/` (see [Example programs](#example-programs)) |

Other targets:

- `make check`: run the unit tests (with `--enable-unit-test`)
- `make uninstall`: uninstall
- `make doc`: generate the API documents (see [Generating the API documents](#generating-the-api-documents))
- `make dist` / `make distcheck`: create / check the source tarball (e.g. `librcsc-20261225.01.tar.gz`).
  The tarball does not contain the files of the CMake build.

## Using librcsc in other programs

The installed header files of librcsc require C++20, so compile the programs using librcsc with C++20.
The CMake target `librcsc::rcsc` adds it, but the options printed by pkg-config and `librcsc-config` do not,
so give `-std=c++20` (or `-std=gnu++20`) yourself with them.

### CMake

The CMake build installs the CMake package configuration files, with which a CMake project can use librcsc:

```
find_package(librcsc CONFIG REQUIRED)
target_link_libraries(your_program PRIVATE librcsc::rcsc)
```

- The imported target `librcsc::rcsc` adds the include directory of librcsc and requires C++20
  (the standard of your target becomes C++20 or later; whether the GNU extensions are used follows your project).
- CMake searches `PREFIX` when `PREFIX/bin` is in `PATH` (e.g. `~/.local/bin` on Ubuntu).
  Otherwise, give the installation directory by `-DCMAKE_PREFIX_PATH=PREFIX` (e.g. `-DCMAKE_PREFIX_PATH=$HOME/.local`).
- A version can be requested, e.g. `find_package(librcsc 20261225.01 CONFIG)`. A newer version of librcsc is accepted
  (see [Checking the version](#checking-the-version)).
- The variables `librcsc_FOUND`, `librcsc_VERSION`, and `librcsc_DIR` are set.

### pkg-config

```
PKG_CONFIG_PATH=$HOME/.local/lib/pkgconfig pkg-config --cflags --libs librcsc
```

It prints `-I$HOME/.local/include -L$HOME/.local/lib -lrcsc -lz -lm`.

### librcsc-config

`librcsc-config` (installed in `PREFIX/bin`) prints the same options:

```
librcsc-config --cflags --libs
librcsc-config --version
```

### Checking the version

The version of librcsc is `YYYYMMDD.NN`: a date, and the number of the version in the day (from `01`).
For example, `20261225.02` is the second version of 2026-12-25.
If your program needs a change made in some version of librcsc, check the version when your program is built,
so that an older librcsc is reported by a clear message instead of compile errors.
The changes of each version are written in [RELEASE_NOTES.md](../RELEASE_NOTES.md),
and [versioning.md](versioning.md) describes how the version is decided.

The installed header file `rcsc/version.h` defines the version by two macros:

| Macro | Value |
|---|---|
| `RCSC_VERSION_NUMBER` | the integer `YYYYMMDDNN` to compare in `#if`, e.g. `2026122501` |
| `RCSC_VERSION_STRING` | the string `"YYYYMMDD.NN"`, e.g. `"20261225.01"` |

An old librcsc, whose version is only the year (e.g. `2026`), does not define them.
`#if` takes an undefined macro as 0, so the check below also rejects such a librcsc.

Write the required version in the same format. In another format, the check may accept a librcsc that is too old:

- In `#if`, always write the 10 digits (e.g. `2026122501`), not only the date (`20261225`).
- In CMake and pkg-config, write `20261225.01`, or only the date `20261225`, which means the first version of the day or later.
  Do not separate the year, the month, and the day (`2026.12.25`).

In the source code (this works with any build system, and checks the header files that are really used):

```cpp
#include <rcsc/version.h>
#if RCSC_VERSION_NUMBER < 2026122501
#error "librcsc 20261225.01 or later is required"
#endif
```

In `configure.ac`, after `AC_LANG([C++])` and after the include directory of librcsc is added to `CPPFLAGS`:

```
AC_MSG_CHECKING([for librcsc 20261225.01 or later])
AC_COMPILE_IFELSE(
  [AC_LANG_SOURCE([[#include <rcsc/version.h>
#if RCSC_VERSION_NUMBER < 2026122501
#error "librcsc is too old"
#endif]])],
  [AC_MSG_RESULT([yes])],
  [AC_MSG_RESULT([no])
   AC_MSG_ERROR([librcsc 20261225.01 or later is required])])
```

In CMake, with the package configuration files of librcsc:

```
find_package(librcsc 20261225.01 CONFIG REQUIRED)
```

The Autotools build of librcsc does not install the package configuration files.
To accept also such a librcsc in CMake, read the version from the header file
(`RCSC_INCLUDE_DIR` is the include directory of librcsc found by your project):

```
file(STRINGS "${RCSC_INCLUDE_DIR}/rcsc/version.h" librcsc_version
  REGEX "^#define RCSC_VERSION_STRING ")
string(REGEX REPLACE ".*\"(.*)\".*" "\\1" librcsc_version "${librcsc_version}")
if(librcsc_version VERSION_LESS 20261225.01)
  message(FATAL_ERROR "librcsc 20261225.01 or later is required (found: ${librcsc_version})")
endif()
```

With pkg-config (the exit status is 0 if the version is new enough):

```
pkg-config --atleast-version=20261225.01 librcsc
```

At run time, `rcsc::version()` returns the version of `librcsc.so` that is really loaded.
If it differs from `RCSC_VERSION_STRING`, your program was compiled with the header files of another version.
The file name of the library (`librcsc.so.20`) does not change with the version of librcsc ([SOVERSION](versioning.md#soversion)),
so your program may load another librcsc, e.g. an old one in `LD_LIBRARY_PATH`,
and then it may work wrongly without an error (e.g. if the size of a class is changed).
`rcsc::check_library_version()` of `rcsc/version.h` compares the two versions. Call it at the beginning of `main()`:

```cpp
#include <rcsc/version.h>
#include <iostream>

int
main()
{
    if ( ! rcsc::check_library_version() )
    {
        std::cerr << "librcsc " << rcsc::version() << " is loaded, but this program"
                  << " is compiled with librcsc " << RCSC_VERSION_STRING << std::endl;
        return 1;
    }
    // ...
}
```

- It is an inline function, so `RCSC_VERSION_STRING` in it is the version of the header files used to compile your program.
  It calls only `rcsc::version()`, which every librcsc has, so it also detects an old librcsc that does not have this function.
- It was added in the version whose item in [RELEASE_NOTES.md](../RELEASE_NOTES.md) describes it.
  Require that version or later when your program is built (see above).
- It checks that the versions are equal, not that the loaded librcsc is new enough.
  Do not accept a newer librcsc at run time: the ABI can change between the versions without changing the SOVERSION.
  Check the required version when your program is built, as above. Then the loaded librcsc, which is the same version
  as the header files, is also the required version or later.

### LD_LIBRARY_PATH

A program linked with librcsc has to find `librcsc.so` when it runs.
If the program does not record the library path (RPATH) and librcsc is not in a system directory, set `LD_LIBRARY_PATH`, e.g. in `~/.bashrc`:

```
export LD_LIBRARY_PATH=$HOME/.local/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}
```

`librcscenv` runs a program with the library directory of librcsc added to `LD_LIBRARY_PATH`:

```
librcscenv ./your_program
```

The tools of librcsc and soccerwindow2 record the library path, so `LD_LIBRARY_PATH` is not needed for them.
Note that `LD_LIBRARY_PATH` is searched before the recorded library path (RUNPATH).
Do not leave the directory of another (e.g. old) librcsc in `LD_LIBRARY_PATH`.
Your program can detect such a librcsc by `rcsc::check_library_version()` (see [Checking the version](#checking-the-version)).

## Generating the API documents

The API documents are generated by Doxygen (and Graphviz for the graphs, if `dot` is found).

```
./cmake-helper.sh doc                  # CMake: generated in build/doc
cmake --build build --target doc       # CMake (the same)
make doc                               # Autotools: generated in doc
```

- Doxygen and Graphviz are found when librcsc is configured (the CMake configure output shows `doxygen:` and `dot:`).
  If you install them later, configure again (`./cmake-helper.sh configure` or `./configure`).
- Without Doxygen, the `doc` target fails with a message.
- The API documents are not generated by the normal build. `make clean-doc` removes them in the Autotools build;
  in the CMake build, remove `build/doc`.
- The bundled simdjson (`rcsc/rcg/simdjson`) is not documented (`EXCLUDE` of `Doxyfile.in`).
  Doxygen 1.9.8 warns only about the members without documents (`is not documented`, about 1400).

## Example programs

`example/` has small programs that use librcsc. They are not installed.
They are built with `-DLIBRCSC_BUILD_EXAMPLES=ON` (CMake, in `build/example`) or `--enable-example` (Autotools, in `example`).

| Program | Description |
|---|---|
| `test_result_writer <GameLogFile>` | reads a game log into memory by `rcsc::gzread_file()`, parses it by `rcsc::rcg::Parser`, and prints the result of the game (an example of `rcsc::rcg::Handler`) |
| `test_loader <GameLogFile>` | reads a game log through `rcsc::gzifstream`, and prints the play modes and the number of the show records |
| `test_gzofstream <OutputFile>` | writes lines to a gzip file by `rcsc::gzofstream` |
| `test_gzifstream <InputFile>` | prints the lines of a gzip file (or a plain file) read by `rcsc::gzifstream` |
| `test_param [options]` | reads the options by `rcsc::ParamMap` from `test.conf` and `test.ini` in the current directory (if they exist; see `example/`) and the command line, and prints them |

## Notes

- librcsc does not use the Boost.System library, which was removed in Boost 1.89.
  The CMake build finds Boost by the `BoostConfig.cmake` provided by Boost 1.70 or later.
- The version history and the major changes are summarized in [RELEASE_NOTES.md](../RELEASE_NOTES.md).

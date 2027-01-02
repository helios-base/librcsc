# Release Notes

librcsc has no official releases, but it has a version `YYYYMMDD.NN`, a date and the number of the version in the day.
The version is raised whenever a change of the library is merged, and this file summarizes
the new features and the major changes of each version (the latest version first).
Each item has the date when the change was made.
The changes that are not in a version yet are written under `## Unreleased`.

- To use a feature of a version, check in your program that librcsc is that version or later.
  See "Checking the version" in [docs/build.md](docs/build.md#checking-the-version).
- See [docs/versioning.md](docs/versioning.md) for how the version is raised.

The first version also has all the changes made since 2026-11-21, when the version was only the year (`2026`).

## 20270102.01

- (2027-01-02) Added `rcsc::PlayerMatcher`, the abstract class of the algorithm that decides which player in the memory of `WorldModel` each seen or heard player is,
  and `WorldModel::setPlayerMatcher()`, which replaces the algorithm with yours.
  The algorithm used so far was moved from `WorldModel` to `rcsc::PlayerMatcherDefault`, and is still the default.

  To replace it, derive a class from `PlayerMatcherDefault`, override `matchSeen()`, `matchHeard()`, or both of them,
  and set it in the constructor or in `initImpl()` of your agent:
  ```cpp
  M_worldmodel.setPlayerMatcher( std::make_shared< MyPlayerMatcher >() );
  ```
  The matcher only decides the pairs of the players. `WorldModel` still updates, creates, and removes the players.
  The comment of `PlayerMatcher` (`rcsc/player/player_matcher.h`) has the rules for the matcher and an example.

  Build your program again, because the sizes of `WorldModel` and `PlayerAgent` changed. You do not need to change your source code.
  Apart from the fixes below, the default gives different results from the previous version only in these rare cases:
  - Your `Localization` reads the players of `WorldModel` in `localizePlayer()`. All the seen players are now localized before the matching,
    so the lists of the players have all the players in the memory, instead of those that are not matched yet.
    After a fullstate message, `playerTypePtr()` of these players can be null until the next decision.
  - Your `Localization` gives a uniform number to a player whose team was not seen, and two or more reports of the players are heard in the same cycle.
  - No decision is made in the cycle of a fullstate message, and in the next cycle a player is heard without a see message.
    `kickableOpponent()` and `maybeKickableOpponent()` can be different.
- (2027-01-02) Fixed `WorldModel`: when two or more players of a team were recognized as the goalie and 17 or more players of the team were in the memory,
  the program could crash or never return from the update by a see message, because the order of the goalies was inconsistent.
- (2027-01-02) Fixed `PlayerObject` made from a seen player: `card()` and `lastSeenMoveAccuracy()` were not initialized until they were updated.
  They are now `NO_CARD` and 1000, and `lastSeenMove()` is `Vector2D::INVALIDATED` instead of (0, 0), as those of the other new players.
- (2027-01-02) Fixed `WorldModel`: the program crashed when the players of a see message were matched with a player in the memory whose `playerTypePtr()` was null,
  i.e. when no decision was made after a fullstate message, or when the type was not registered in `PlayerTypeSet`. The matching now uses the default type for the player.
- (2027-01-02) Fixed `WorldModel`: when a see message that arrived after the decision removed the kickable player from the memory, the removed player was read in the next cycle.
  `kickableTeammate()` and `kickableOpponent()` now return null after such a message.
- (2027-01-02) Fixed `WorldModel`: when a player of the unknown team was recognized as the opponent goalie by the audio information, it stayed in `unknownPlayerObjects()`.
  It is now moved to `opponentObjects()`, and is found by `getTheirGoalie()`, and by `theirPlayer()` if the uniform number of the goalie is known.
  The player type of the heard goalie is also set before the kickable players are decided in the cycle, as those of the other heard players.
- (2027-01-02) Fixed `PlayerObject::id()`: two players of `WorldModel` could have the same value, because the values restarted from 1 by a fullstate message, or when another `WorldModel` in the program was updated.
  They now keep increasing in the program, and are never used again for another player.
  The library no longer calls `PlayerObject::reset_player_count()`, which is only for the tests.
- (2027-01-02) Fixed `PlayerObject::seenVelCount()`: it stayed 0 after the velocity was seen once. It is now the number of the cycles since then, as those of the ball and self.
  If your program uses a condition such as `player->seenVelCount() == 0`, the condition is now true only in the cycle in which the velocity was seen,
  calculated from the two seen positions, or given by a fullstate message.
- (2027-01-02) Fixed `WorldModel`: when a fullstate message that arrived after the decision removed the kickable player of the unknown team, the removed player was read in the next cycle,
  or another player was regarded as the kickable player. `kickableOpponent()` now returns null after such a message.
- (2027-01-02) Fixed `AbstractPlayerObject::setPlayerType()`: if the type was not registered in `PlayerTypeSet`, `playerTypePtr()` became null, and the program could crash at the decision.
  The default type is now used for such a player.
- (2027-01-02) Fixed `PlayerObject` made from a seen player: when the velocity was seen, `seenVel()` stayed (0, 0) and `seenVelCount()` stayed 1000. They are now the seen velocity and 0.
  As a result, if such a player is seen again and its velocity is not known, the interception prediction uses the velocity seen before, as it does for the other players.
- (2027-01-02) Fixed `WorldModel`: if your `Localization` gave a seen player a uniform number other than 1 to 11, the program wrote out of the range of an array.
  Such a number is now replaced with `Unum_Unknown`, and the number of the replaced players is reported to `std::cerr`.

## 20270101.03

- (2027-01-01) Added the virtual function `copy()` to `rcsc::NeckAction`, `ViewAction`, `FocusAction` and `ArmAction`. It returns the copy of the action as `std::unique_ptr`.
  The result can be given as it is, e.g. `agent->setNeckAction( neck->copy() )`, without the `std::unique_ptr< NeckAction >( neck->clone() )` of `20270101.02`.
  It can also be kept by a `std::shared_ptr`, e.g. `NeckAction::Ptr ptr = neck->copy();`.

  `clone()`, which returns a raw pointer, works as before, but is deprecated (`[[deprecated]]`), and will be removed in a later version.
  The classes that override only `clone()` still work, because `copy()` calls `clone()` by default, and the compiler does not warn about them.
  To change your program:
  - Replace the calls of `clone()` with `copy()`.
  - In the derived classes, override `copy()` instead of `clone()`:
    ```cpp
    // before
    rcsc::NeckAction * clone() const
      {
          return new Neck_TurnToPoint( M_points );
      }

    // after
    std::unique_ptr< rcsc::NeckAction > copy() const override
      {
          return std::make_unique< Neck_TurnToPoint >( M_points );
      }
    ```
  - Every class must override one of the two. They are no longer pure virtual, so the compiler does not find a class without both of them,
    and a call of `copy()` or `clone()` of such a class never returns.
  - If a class is derived from another class that can be copied, change both of them together.

## 20270101.02

- (2027-01-01) The functions that own the given objects take `std::unique_ptr`, e.g.
  `agent->setNeckAction( std::make_unique< Neck_ScanField >() )` instead of `agent->setNeckAction( new Neck_ScanField() )`:
  - `rcsc::PlayerAgent`: `setArmAction()`, `setNeckAction()`, `setViewAction()`, `setFocusAction()`, `setIntention()`,
    `addSayMessage()`, `addSayMessageParser()`, and `addFreeformMessageParser()`
  - `rcsc::ActionEffector::addSayMessage()`
  - `rcsc::CoachAgent`: `doSendCLang()` and `addSayMessageParser()`
  - `rcsc::CLangTokenRule::setCondition()` and `addDirective()`, `rcsc::CLangInfoMessage::addToken()`,
    `rcsc::CLangDirectiveCommon::setPlayers()` and `addAction()`, and the constructors of `rcsc::CLangActionMark` and `rcsc::CLangActionBallTo`

  The forms taking a raw pointer work as before, but are deprecated (`[[deprecated]]`), and will be removed in a later version.
  To change your program:
  - Replace `new T( ... )` in the argument with `std::make_unique< T >( ... )`.
  - `clone()` of the actions still returns a raw pointer. Give it as `std::unique_ptr< NeckAction >( neck->clone() )`.
  - To cancel the intention, include `rcsc/player/soccer_intention.h` and call `setIntention( std::unique_ptr< SoccerIntention >() )`.
    `setIntention( nullptr )` calls the deprecated form while it exists.
  - A `std::shared_ptr` (e.g. `NeckAction::Ptr`) cannot be given.
- (2027-01-01) `rcsc::PlayerAgent::addSayMessage()` deletes the message if the communication is not allowed (`--use_communication false`).
  The message was never deleted.

## 20270101.01

- (2027-01-01) The agents can connect to rcssserver by TCP (rcssserver 20, not released yet, whose TCP ports are disabled by default).
  The new option `--transport udp|tcp` of the players, the online coaches and the trainers selects the connection.
  The default is `udp`. The option can also be written in the configuration files, e.g. `transport : tcp`.
  See [docs/network.md](docs/network.md) for the parameters of rcssserver and the rules of TCP: e.g. the compression is not used,
  a command longer than 8191 bytes is not sent, a message longer than 8192 bytes is given to the agent whole,
  and the agent waits for the connection at most 5 seconds.
  When the server closes the connection, `rcsc::OnlineClient` takes the server as stopped, and `run()` ends.
  On TCP, as on UDP, the log of the commands of rcssserver (`.rcl`) may not contain the `(bye)` of some agents at the end of a game.
  rcssserver takes the end of the connection as `(bye)`, so the game is not affected.
  - Added the constructor `rcsc::OnlineClient( const std::string & transport )` and `OnlineClient::isSupportedTransport()`.
    The constructor without arguments uses UDP, as before.
  - Added `transport()` to `rcsc::PlayerConfig`, `CoachConfig` and `TrainerConfig`.
    `PlayerAgent`, `CoachAgent` and `TrainerAgent` fail `init()` with an unknown value.
  - The sizes of `rcsc::OnlineClient`, the three Config classes and the three agent classes are changed. Rebuild all the programs
    that use librcsc, also if they do not use TCP: the SOVERSION is not changed, so the dynamic linker does not detect
    a program built with the old header files.
- (2026-12-31) `rcsc::OnlineClient::run()` waits for the messages by `poll()` instead of `select()`.
  The calls of the event handlers and their arguments are not changed. The differences are:
  - The error printed when the wait fails (e.g. interrupted by a signal) begins with `poll:` instead of `select:`.
  - A socket whose descriptor is 1024 or more can be used. `select()` could not wait for it.
  - If an event handler calls `connectTo()` again, the loop waits for the new connection.
  - If the agent calls `setServerAlive( true )` without a connection (`connectTo()` is not called, or failed),
    the loop ends and `handleExit()` is called. It was undefined behavior.
- (2026-12-31) Removed `rcsc::AbstractSocket` (`rcsc/net/abstract_socket.h`). `rcsc::UDPSocket` has all of its public functions,
  and the messages are sent and received as before. The other changes of `rcsc::UDPSocket` are:
  - Removed `readDatagram( buf, len )`, which overwrote the destination of `writeDatagram( data, len )`
    with the sender of the received datagram. Use `readDatagram( buf, len, &from )`.
  - It can be neither copied nor derived from.
  - Its size is changed. A program that uses `rcsc::UDPSocket` directly must be rebuilt: the SOVERSION is not changed,
    so the dynamic linker does not detect a program built with the old header file.
  - The error printed by the constructors is one line that begins with `(UDPSocket)` and has the reason,
    instead of 1 to 3 lines that begin with `(AbstractSocket::...)`.
  - A null host name is an ordinary error. The output to `std::cerr` was lost after it.
  - If close-on-exec cannot be set to the descriptor, the constructors fail. The failure was ignored.

  If you install librcsc over an older version, remove the old `include/rcsc/net/abstract_socket.h` in the install directory by hand.
- (2026-12-31) Rewrote `rcsc::TCPSocket` (`rcsc/net/tcp_socket.h`). It is not compatible with the old one, which waited in its
  constructor and in `readFromStream()` without a time limit. If its descriptor was made non-blocking,
  `readFromStream()` returned 0 both for a closed connection and for no data.
  - `TCPSocket::connect( hostname, port, timeout_msec, &failure )` returns the connected socket, or a closed one with the reason.
  - `write()` and `read()` never wait. Their result tells whether some bytes are written or read, nothing can be done now,
    the peer closed the connection, or the operation failed. A write to a closed connection does not raise `SIGPIPE`.
  - It can be moved, but not copied.
  - Removed the constructor with a host name and a port, `connect()` without arguments, `writeToStream()`, `readFromStream()`,
    and the functions of `rcsc::AbstractSocket` other than `fd()`, `isOpen()` and `close()`.

## 20261229.01

- (2026-12-29) Added `rcsc::check_library_version()` to `rcsc/version.h`. It returns true if the version of the library loaded at run time
  (`rcsc::version()`) is that of the header files used to compile the program (`RCSC_VERSION_STRING`).
  Call it at the beginning of `main()` to detect another librcsc loaded by the dynamic linker, e.g. an old one in `LD_LIBRARY_PATH`
  (see "Checking the version" in [docs/build.md](docs/build.md#checking-the-version)).
  It is an inline function that calls only `rcsc::version()`, so it also detects an old librcsc without this function.
  To use it, require this version or later when your program is built.
  The `installed_version` test checks that it returns false with a fake librcsc of another version in `LD_LIBRARY_PATH`.
- (2026-12-29) The player predicates are given only by reference. Removed all the forms taking a player predicate by pointer:
  - the forms taking a raw pointer, which were deprecated in `20261225.01`: the constructors of `rcsc::AndPlayerPredicate`,
    `OrPlayerPredicate` and `NotPlayerPredicate` taking `const PlayerPredicate *`,
    and `rcsc::WorldModel::getPlayers()` and `countPlayer()` taking `const PlayerPredicate *`
  - the forms taking `std::shared_ptr< const PlayerPredicate >` (`PlayerPredicate::ConstPtr`):
    the constructor of `rcsc::NotPlayerPredicate`, and `rcsc::WorldModel::getPlayers()` and `countPlayer()`
  - The constructor of `rcsc::ExistNearPlayerPlayerPredicate` takes the predicate by reference, instead of `PlayerPredicate::ConstPtr`,
    e.g. `ExistNearPlayerPlayerPredicate( wm, OpponentPlayerPredicate( wm ), 3.0 )`.

  Pass the predicates by reference instead, e.g. `wm.getPlayers( TeammatePlayerPredicate( wm ) )` (see `20261225.01`).
  If you have a `PlayerPredicate::ConstPtr`, pass `*ptr`. The predicates keep the copies made by `clone()`.
  A call with `new` or a `std::shared_ptr` does not compile.
- (2026-12-29) Removed `rcsc/player/player_evaluator.h` (`rcsc::PlayerEvaluator`, its 6 derived classes,
  and `rcsc::PlayerEvaluatorComparator`), which was deprecated in `20261225.01`. Use a lambda instead (see `20261225.01`).
  If this librcsc is installed over an older one, the old `include/rcsc/player/player_evaluator.h` remains in the installation directory.
  Remove it (e.g. `rm ~/.local/include/rcsc/player/player_evaluator.h`), so that it is not included by mistake.
- (2026-12-29) `rcsc::TeamGraphic::XpmTile::height()` returns the height of the tile. It returned the width,
  which is the same value for the tiles of 8x8 pixels made by librcsc.
- (2026-12-29) librcsc is built with Clang 18 without warnings. The public headers `rcsc/common/team_graphic.h`
  and `rcsc/player/ball_object.h` no longer cause the warnings of Clang in the programs using librcsc.
  The CI also builds and tests librcsc with Clang (the CMake build on Ubuntu 24.04).
- (2026-12-29) The API documents are generated in English (`OUTPUT_LANGUAGE` of `Doxyfile.in`),
  and the include graphs of up to 100 files are drawn (`DOT_GRAPH_MAX_NODES`, e.g. the graph of `rcsc/geom/vector_2d.h`).
- (2026-12-29) `rcsc::GradationColorProvider::convertToColor()` (`rcsc::ThermoColorProvider` and `rcsc::GrayScaleProvider`)
  no longer reads out of its colors at 1.0 (Issue #158).
  A value greater than 1.0 (including +inf) is the last color, and a value less than 0.0 (including -inf) and NaN are the first color.
  Before, they gave wrong colors (e.g. black for 1.5 in the thermo colors), and the values far out of the range and NaN were undefined behavior.
  The colors of the values in [0.0, 1.0) are not changed.
- (2026-12-29) The constructor of `rcsc::RGBColor` treats NaN in the components and the alpha value as 0.0.
  NaN was kept, and `name()` and `red8bit()` etc. were undefined behavior.
- (2026-12-28) The `find_package` test of CTest runs its program without `LD_LIBRARY_PATH`,
  and checks that the program loads the librcsc installed for the tests (Issue #161).
  Another librcsc in `LD_LIBRARY_PATH` (e.g. an old one in `~/.local/lib`) was loaded,
  so the test failed if its version was different, and passed with the wrong library if its version was the same.

## 20261227.01

- (2026-12-27) `rcsc::Heatmap::setHeaderRange()` specifies the range written in the header of the text,
  instead of the minimum and the maximum of the values (Issue #159).
  If the same range (e.g. 0 to 1) is written in every cycle, the same color always means the same value in soccerwindow2.
  - The range is widened if some values are out of it. The text does not change if the range is not specified.
  - The format is not changed, so the readers do not need to be updated.
  - The programs using `rcsc::Heatmap` must be rebuilt, because the size of the class is changed.

## 20261226.02

- (2026-12-26) `rcsc::DebugClient::addCircle()` and `rcsc::CoachDebugClient::addCircle()` now write the specified color (Issue #153).
  The color was ignored, so soccerwindow2 painted the circles in the default color.
  If the color is not specified, the empty color (`""`) is no longer written, as in the other shapes.

## 20261226.01

- (2026-12-26) New class `rcsc::Heatmap` (`rcsc/common/heatmap.h`): the values on the cells of a grid,
  written as one line of text, which soccerwindow2 will paint on the field.
  - The grid covers any rectangle, e.g. the whole field, or only the area around a player.
    It is made from the rectangle and the size of a cell, or from the center of the first cell (`Heatmap::from_first_cell()`),
    which suits the points already decided by the agent.
  - The values are rounded to 3 decimal places by default, and written with the fewest bits that can hold them
    (`rcsc::Heatmap::Precision` changes the number of the decimal places, or specifies 8, 16 or 32 bits).
    Then the reader can print the same numbers as the writer, without a line of the debug log for each cell.
  - Each cell can have an index number (`setIndex()`), which is written as another heatmap named `<name>#index`.
  - The text is compressed by zlib and written in base64, so it can also be made by the standard library of Python.
    librcsc built without zlib writes the text without the compression, and cannot read the compressed text.
  - Broken text is rejected with a reason, and no exception is thrown.
- (2026-12-26) The agents can write the heatmaps to the debug log and to the debug server.
  The log and the messages do not change unless the heatmaps are used.
  - `rcsc::Logger::addHeatmap()` writes a heatmap as one line of the new type `h`.
    The index numbers, if any, are written as the next line.
  - `rcsc::DebugClient::addHeatmap()` sends each heatmap as another message, `(debug-heatmap CYCLE,STOPPED (SIDE UNUM) TEXT)`,
    after the main message, and writes it to the `.dcl` file.
    A message that does not fit in a UDP datagram (65507 bytes) is only written to the file, with a warning.

## 20261225.01

- (2026-11-21) Added this release notes file to track new features and major changes.
- (2026-11-21) Boost:
  - Boost is now used as header-only; the Boost.System library is no longer required.
    librcsc can now be built with Boost 1.89 or later, in which the Boost.System library was removed.
  - The minimum required Boost version is now 1.70.
  - The CMake build finds Boost with the `BoostConfig.cmake` provided by Boost (`find_package(Boost 1.70 CONFIG)`),
    instead of the FindBoost module of CMake.
  - The installed header files no longer include the Boost headers, so the programs using librcsc do not need Boost unless they use it themselves.
    A program that used the headers included through the librcsc headers (e.g. `boost/scoped_ptr.hpp`, `boost/array.hpp`,
    or the standard headers included by them) must include them directly.
  - `librcsc.spec.in`: the devel package no longer requires `boost-devel`.
- (2026-11-21) CMake build: the build is fixed, and the same files as the Autotools build are installed.
  - Fixed the build error caused by the missing check of `netinet/in.h`.
  - The missing header files `rcsc/player/world_state.h` and `rcsc/time/time_stamp.h` are installed.
    The programs including `rcsc/player/world_model.h` or `rcsc/time/timer.h` could not be compiled with the librcsc installed by CMake.
  - `rcgvalidator` is built and installed, and `rcg2csv` is installed.
  - `rclmtableprinter` is built from `tableprinter.cpp`. It was built from the source of `rcgresultprinter` by mistake.
  - `librcsc.so` is linked with zlib, so the programs using librcsc do not need to link zlib themselves.
  - The development tool `object_table_printer` (not installed) is also built, as in the Autotools build.
- (2026-11-21) CMake build: modernized.
  - The minimum required CMake version is now 3.16.
  - The default installation directory is changed from `~/local` to `~/.local`.
    A build directory configured before keeps `~/local` in the cache.
    To move to `~/.local`, remove the old build directory (or give `-DCMAKE_INSTALL_PREFIX=$HOME/.local`),
    and remove the files installed in `~/local` if they are no longer needed.
    Remove `~/local/lib` from `LD_LIBRARY_PATH` if it is set, because `LD_LIBRARY_PATH` is searched before the library path recorded in the programs.
  - The CMake package configuration files are installed in `PREFIX/lib/cmake/librcsc` (CMake build only, not Autotools).
    The other CMake projects can use librcsc by `find_package(librcsc CONFIG REQUIRED)` and
    `target_link_libraries(<target> PRIVATE librcsc::rcsc)`, which adds the include directory and requires C++17.
    A version can be requested, e.g. `find_package(librcsc 2024 CONFIG)` accepts librcsc 2026 (a newer version is accepted).
    CMake also searches `PREFIX` when `PREFIX/bin` is in `PATH` (e.g. `~/.local/bin` on Ubuntu);
    otherwise give the installation directory by `-DCMAKE_PREFIX_PATH=PREFIX`.
  - The installed programs record the relative path to librcsc (RPATH `$ORIGIN/../lib`),
    so `LD_LIBRARY_PATH` is not needed to run them, as in the Autotools build.
  - Added the `uninstall` target (`cmake --build build --target uninstall`), which removes the files listed in `install_manifest.txt`
    and the directories `PREFIX/include/rcsc` and `PREFIX/lib/cmake/librcsc` if they become empty.
  - `CMAKE_CXX_FLAGS` given by the user is no longer overwritten. The warning options (`-W -Wall`) are added to the targets of librcsc.
  - All the installation directories follow `GNUInstallDirs` (e.g. `CMAKE_INSTALL_LIBDIR` for `librcsc.pc`).
- (2026-11-21) Tests of the CMake build (run them by `./cmake-helper.sh test` or `cd build && ctest --output-on-failure`):
  - The unit tests (CppUnit) in `rcsc/geom` and `rcsc/clang` are built and run by CTest, the same programs as `make check` of the Autotools build.
    CppUnit is found by pkg-config. Without CppUnit, the unit tests are not built and the other tests are run.
    `-DBUILD_TESTING=OFF` disables all the tests.
  - New tests of the installation: `install` (installs librcsc into `test-install` in the build directory;
    `install_manifest.txt` of the user's installation is kept), `installed_headers` (each installed header file can be compiled alone,
    e.g. no header file is missing in the installation), and `find_package` (a CMake project can use the installed librcsc by
    `find_package(librcsc CONFIG)` and `librcsc::rcsc`).
- (2026-11-21) Added `cmake-helper.sh`, shortcuts for the frequently used CMake commands
  (`configure`, `build`, `test`, `install [--prefix DIR]`, `uninstall`, `check-headers PREFIX`, `clean`).
  The commands are printed before they are run. Run `./cmake-helper.sh help` for the usage.
  `./cmake-helper.sh check-headers PREFIX` checks the header files installed in `PREFIX`, also for librcsc installed by Autotools.
- (2026-11-21) Fixed the header files that could not be compiled alone: `rcsc/ann/bpn1.h` (missing `<iterator>`)
  and `rcsc/geom/polygon_2d.h` (it now includes `rcsc/geom/vector_2d.h`).
- (2026-11-21) CMake build: `config.h` is searched in the build directory before the source directory,
  so that the CMake build is not affected by `config.h` of the Autotools build configured in the source directory.
- (2026-11-21) Autotools build: `librcsc.so` is linked with the C++ linker, so `libstdc++` is recorded as its dependency.
- (2026-11-21) The package version of the Autotools build (`AC_INIT`) is now 2026, the same as the CMake build.
  It is shown by `librcsc-config --version` and pkg-config (`pkg-config --modversion librcsc`).
- (2026-11-21) `librcsc-config --libs` prints `-lrcsc -lz -lm`, the same as pkg-config.
  It printed the libraries that no longer exist (e.g. `-lrcsc_agent`).
- (2026-11-21) Moved `rcsc/action`, which has not been built since 2022, to `obsolete/action`.
- (2026-11-21) Unit tests (Autotools):
  - CppUnit is now found by pkg-config (`cppunit.pc`), so `./configure --enable-unit-test` works with CppUnit 1.13 or later,
    which no longer provides `cppunit-config`. pkg-config is now needed to run `./bootstrap`.
  - Fixed the unit tests that could not be compiled (`rcsc/geom/test_rundom_convex_hull.cpp` and `rcsc/clang/test_clang_parser.cpp`).
  - Run the tests with `./configure --enable-unit-test` and `make check` (CppUnit is needed, e.g. `libcppunit-dev` on Ubuntu).
- (2026-11-21) Fixed the build errors with GCC 15 (e.g. Ubuntu 26.04):
  - Added `#include <algorithm>` to the files that use the algorithms, which are no longer included through the other standard headers.
  - Patched the bundled simdjson 3.8.0 with the upstream fix for GCC 15 (the calls of the member functions of the derived class in `base_formatter`).
- (2026-11-21) Added the CI with GitHub Actions (`.github/workflows/build.yml`).
  It builds and installs librcsc with CMake and Autotools on Ubuntu 24.04 and 26.04, and runs the unit tests with Autotools.
- (2026-11-21) CI: more checks.
  - The CMake jobs run the tests by `cmake-helper.sh` (the unit tests and the tests of the installation),
    and check that the uninstall removes all the installed files.
  - The Autotools jobs check that each installed header file can be compiled alone (`cmake-helper.sh check-headers`),
    and check the source tarball (`make distcheck`, with the unit tests).
  - A job compares the files installed by CMake and Autotools (except `lib/cmake/librcsc/` of CMake and `.la` of Autotools).
- (2026-11-21) Documents: `README.md` describes the quick start with `cmake-helper.sh` on Ubuntu 24.04 and 26.04
  (the default installation directory is `~/.local`). The details are moved to `docs/build.md`:
  the commands of `cmake-helper.sh`, the options of CMake, the installed files and the uninstall,
  the migration from `~/local`, the tests, the Autotools build, using librcsc from other programs
  (CMake, pkg-config, `librcsc-config`, `LD_LIBRARY_PATH`), and the API documents.
- (2026-11-21) CMake build: the generated `Doxyfile` enables the graphs (`HAVE_DOT`) if Graphviz (`dot`) is found, as in the Autotools build.
- (2026-11-21) Added the check of the installed tools: the `installed_tools` test of CMake, `./cmake-helper.sh check-tools PREFIX`,
  and the CI of Autotools check that the installed tools run without `LD_LIBRARY_PATH` and use librcsc in the same installation.
  `docs/build.md` describes that `sudo ldconfig` is needed after installing librcsc into a system directory such as `/usr/local`.
- (2026-11-24) Support the new server parameters of rcssserver 20 for the TCP and WebSocket connections:
  `tcp_port`, `tcp_coach_port`, `tcp_olcoach_port`, `ws_port` and `ws_allowed_origins`.
  librcsc only reads them; the clients of librcsc still connect with UDP.
  - rcssserver does not send these parameters to players and coaches,
    but writes them to the game log (rcg) and sends them to monitors.
  - `rcsc::ServerParam`: new accessors `tcpPlayerPort()`, `tcpTrainerPort()`, `tcpOnlineCoachPort()`, `wsPort()` and `wsAllowedOrigins()`.
    0 means that TCP or WebSocket is disabled.
    If a TCP port parameter is -1, the accessor returns the matching UDP port number (`playerPort()`, `trainerPort()` or `onlineCoachPort()`), as rcssserver does.
    `ServerParam::toServerString()` also prints these parameters.
  - `rcsc::rcg::ServerParamT`: new members `tcp_port_`, `tcp_coach_port_`, `tcp_olcoach_port_`, `ws_port_` and `ws_allowed_origins_`,
    which are converted by `ServerParam::convertFrom()` and `convertTo()`.
    The rcg files of rcssserver 20 are read without the warnings `Unsupported parameter.` for these parameters.
  - The sizes of `rcsc::ServerParam` and `rcsc::rcg::ServerParamT` are changed.
    Rebuild the programs built with librcsc of the develop branch before this change (the library version 20 is not released yet).
- (2026-11-24) Tests: added the unit test `run_test_server_param` (`rcsc/common`, CMake and Autotools).
  The unit tests of the CMake build are run with `LD_LIBRARY_PATH` set to the library directory in the build tree,
  so they test the built librcsc even if `LD_LIBRARY_PATH` contains an installed librcsc.
- (2026-11-24) Fixed the values of the noise rate parameters of the player types written by librcsc
  (`rcsc::rcg::PlayerTypeT::toServerString()` and `toJSON()`).
  `focus_dist_noise_rate`, `land_dist_noise_rate` and `land_focus_dist_noise_rate` were written with the value of `dist_noise_rate`.
  The rcg files written by librcsc (e.g. by `rcgrenameteam`, `rcgreverse`, `rcgverconv` and soccerwindow2) had the wrong values;
  with the default values of rcssserver, `land_dist_noise_rate` and `land_focus_dist_noise_rate` became 0.0125 instead of 0.00125.
  The rcg files written by rcssserver are not affected.
- (2026-11-24) Tests: added the unit test `run_test_rcg_types` (`rcsc/rcg`, CMake and Autotools).
  It checks that each parameter of `PlayerTypeT` is written with its own value.
- (2026-11-24) Tests and tools for the development of the rcg parser (see `docs/build.md`):
  - The unit test `run_test_rcg_parser` (`rcsc/rcg`, CMake and Autotools) reads the first records of real game logs
    (text v5 and v6, and JSON) in `rcsc/rcg/test_data`.
  - `rcg_parser_bench` (built in `src/`, not installed) measures the time to load game logs.
  - `test/compare_rcg_output.sh` checks that two builds of librcsc read the same data from game logs, by the outputs of `rcgverconv`.
- (2026-11-24) The bundled simdjson, used by the JSON rcg parser, is updated from 3.8.0 to 5.1.1.
  The 9 warnings of GCC 15 in `simdjson.cpp` (`-Wtemplate-id-cdtor`) are gone,
  and the fix for GCC 15 applied to 3.8.0 is included in 5.1.1.
  The header files of simdjson are not installed, so the programs using librcsc are not affected.
  Compiling `simdjson.cpp` takes longer (about 9 seconds instead of 3 with `-O3`).
- (2026-11-24) Moved the old JSON rcg parser `rcsc/rcg/parser_json.{h,cpp}`, which has never been built, to `obsolete/rcg`.
  Deleted the bundled nlohmann/json (`rcsc/rcg/nlohmann/json.hpp`), which only this parser used.
- (2026-11-25) New function `rcsc::gzread_file()` (`rcsc/gz/gzread_file.h`, also included by `rcsc/gz.h`)
  reads a whole file into memory: a gzip file is decompressed with zlib, and any other file is read as it is.
  It is faster than reading the file through `rcsc::gzifstream`.
  A gzip file that ends in the middle is read up to there, with a warning.
- (2026-11-25) The rcg parser parses the game log in memory, which is faster:
  - New functions `rcsc::rcg::Parser::create( const char * data, std::size_t size )` and
    `Parser::parse( const char * data, std::size_t size, Handler & handler )` for the whole game log in memory
    (e.g. read by `rcsc::gzread_file()`).
  - `Parser::parse( const std::string & filepath, Handler & )` reads the file by `rcsc::gzread_file()`, so it can read a gzip file.
    It can be called on the derived classes (e.g. `ParserV4`), which hid it before.
  - `ParserV4::parse( std::istream &, Handler & )` and `ParserSimdJSON::parse( std::istream &, Handler & )`
    read the stream into memory and parse it there, so the programs using them (e.g. soccerwindow2) also get faster.
  - A JSON game log of one record per line, as rcssserver writes it, is parsed line by line.
    A JSON game log whose last `]` is missing (rcssserver stopped abnormally) can be read.
    The other JSON game logs (e.g. in one line, or pretty-printed) are parsed as one JSON document as before.
  - The JSON parser stops if `Handler::handleLogVersion()` returns false, as the text parser does.
    A handler that returns false for the version -1 (JSON) no longer reads JSON game logs.
  - The virtual functions of `Parser` are changed. Rebuild the programs built with librcsc of the develop branch before this change.
- (2026-11-25) The tools (`rcg2csv`, `rcg2txt`, `rcgrenameteam`, `rcgresultprinter`, `rcgreverse`, `rcgvalidator` and `rcgverconv`)
  read the game log by `rcsc::gzread_file()` and parse it in memory.
  - `rcgresultprinter` no longer writes the decompressed gzip file to the temporary file `temp.rcg`.
  - `rcg2csv` and `rcgvalidator` accept JSON game logs explicitly.
    They returned false from `handleLogVersion()` for JSON (`rcgvalidator` printed `Unsupported RCG version -1`),
    and read JSON game logs only because the JSON parser ignored it.
  - Fixed the dates printed by `rcgresultprinter`, which could be one hour off,
    because `tm_isdst` was not initialized before `mktime()`.
- (2026-11-25) Tests: added the unit test `run_test_gzread_file` (`rcsc/gz`, CMake and Autotools).
- (2026-11-25) The rcg parser parses the lines of a game log in parallel, which makes loading a game log about twice as fast:
  - The text game logs (v4 to v6) and the JSON game logs of one record per line are parsed by several threads,
    if they have many lines (at least 1024 lines for a thread).
  - The handler is always called in the thread that calls `parse()`, in the order of the lines,
    so the handlers do not need to be thread-safe.
  - New functions `rcsc::rcg::Parser::setMaxThreads( int n )` and `Parser::maxThreads()`:
    the upper limit of the number of the threads. The default is the smaller of the number of the hardware threads and 8.
    `setMaxThreads( 1 )` disables the parallel parsing, e.g. for a program that processes many game logs in parallel processes.
  - The return values of the handler's functions no longer stop the parsing (the JSON parser stopped before).
    An exception thrown by the handler goes out of `parse()`.
  - A line that cannot be parsed is skipped with a message, and the parsing goes on.
    Before, the parsing stopped there and `parse()` returned false.
  - `rcsc::rcg::Handler::handleTimestamp()` is now virtual. Rebuild the programs built with librcsc of the develop branch before this change.
  - librcsc is linked with the thread library (`Threads::Threads` of CMake, `-pthread` of Autotools).
- (2026-11-25) Tests: added the unit test `run_test_rcg_line_parser` (`rcsc/rcg`, CMake and Autotools).
- (2026-11-25) libdeflate (optional): if it is found, `rcsc::gzread_file()` decompresses gzip files with libdeflate,
  which is about twice as fast as zlib (e.g. loading a game log by the tools takes about 35% less time).
  - It is used if it is found. `-DENABLE_LIBDEFLATE=OFF` (CMake) or `--without-libdeflate` (Autotools) disables it,
    and `--with-libdeflate` makes it an error of `configure` if it is not found. Install it by `sudo apt install libdeflate-dev` on Ubuntu.
  - zlib is still used to read a broken gzip file (e.g. one that ends in the middle) up to where it is broken,
    to write gzip files, and for the gzip streams (`rcsc::gzifstream`, `rcsc::gzofstream`).
  - `librcsc.so` is linked with libdeflate if it is used. The programs using librcsc do not need it themselves.
  - CI: the CMake jobs build librcsc with libdeflate, and the Autotools jobs without it.
- (2026-11-25) Fixed the problems of the rcg parsers in reading broken or new game logs:
  - Text (v4 to v6): a record name longer than 31 characters overflowed a buffer.
    The player number 0 in a show wrote outside the array of the players.
    A show with a broken time or ball was not rejected. A broken header (e.g. `ULGx`) threw an exception.
    An empty line was an error. An unknown record now is skipped and reported once in a process.
    The strings of a team graphic were read only up to 15 characters. The team name `null` in a team line is now empty, as in a show line.
  - JSON: the server version and the timestamp are passed to the handler (`handleServerVersion()`, `handleTimestamp()`).
    The view quality of a player was stored as 1 or 0 instead of `'h'` or `'l'`,
    so a JSON game log rewritten by the tools (e.g. `rcgverconv`) had `"vq":"l"` for all the players,
    and a text game log converted from JSON had a control character there.
    The players of a show are placed by their side and number, not by the order in the array;
    the fields that the server may omit keep their default values, and illegal players are skipped.
    An unknown record or key is skipped and reported once in a process (it stopped the whole parsing before).
    `ParserSimdJSON::parseData()` (for a live connection) returns false for a broken message instead of throwing an exception.
- (2026-11-25) `rcgreverse`, `rcgrenameteam` and `rcgverconv` write the server version and the timestamp of a JSON game log
  to the output, instead of `"version":"unknown"`: the beginning of the output is written before the first record,
  after the version and the timestamp are read.
- (2026-11-25) `rcgversion` prints the version 6 (it printed `json`), and `unknown` for an unknown version.
- (2026-11-28) Formation (for the undo of the formation editor of soccerwindow2, https://github.com/helios-base/librcsc/issues/124):
  - `rcsc::FormationData` can be copied and moved (the copy constructor and the copy assignment were deleted).
  - New function `rcsc::Formation::setPositionPairs( const std::array< int, 11 > & pairs )` sets the position pairs of all players at once.
    It checks that the paired players refer to each other, and changes nothing if they do not.
    Unlike `setPositionPair()`, it can change the pairs at once, e.g. from 2-3 and 4-5 to 2-4 and 3-5.
  - Fixed `FormationData::data()`, `replaceData()`, `removeData()` and `changeDataIndex()` (the old index),
    which accepted the index equal to the number of the data and accessed past the end.
  - The paired players read from a formation file always refer to each other.
    In the formation files, -1 means that the paired player refers to this player.
    If the referred player came after the referring player in the file (e.g. 2 is paired with 3, and 3 has -1),
    the -1 was kept, and only one of the paired players referred to the other.
    Now such -1 is replaced with the number of the referring player. A -1 that no player refers to is kept.
  - The JSON formation files are checked for the consistency of the position pairs, as the other formats are.
    A JSON formation file in which a player refers to a player that does not refer back (e.g. 2 is paired with 3, and 3 has 0) cannot be read.
  - `FormationParser::checkPositionPair()` (protected) takes `Formation::Ptr` instead of `Formation::ConstPtr`,
    because it completes the position pairs as above.
- (2026-11-28) Tests: added the unit test `run_test_formation` (`rcsc/formation`, CMake and Autotools).
- (2026-12-16) C++20 (`docs/plan/2026-12-16-00_cxx20-migration.md`, Phase 1):
  - librcsc requires a C++20 compiler, and is compiled with `-std=c++20` (without the GNU extensions) by both the CMake and the Autotools builds.
    Both builds used `-std=c++17` before.
    The CMake build adds `-std=c++20` even if the default mode of the compiler is `gnu++20` or later.
  - The programs using librcsc have to be compiled with C++20, because the installed header files require it.
    The CMake target `librcsc::rcsc` (`find_package(librcsc CONFIG)`) requires C++20, so CMake adds it to the programs using the target.
    pkg-config and `librcsc-config` do not print `-std=c++20`; give it yourself.
  - The Autotools build uses `AX_CXX_COMPILE_STDCXX([20], [noext], [mandatory])`. The unused `m4/ax_cxx_compile_stdcxx_14.m4` and `m4/ax_cxx_compile_stdcxx_17.m4` are removed.
  - Tests: `test/check_cxx_standard.sh` checks that `-std=c++20` is used (run by the CI for both builds).
    The `installed_headers` test compiles each installed header file with C++20, and the `find_package` test checks that `librcsc::rcsc` requires C++20.
- (2026-12-16) The byte order and pi by C++20 (`docs/plan/2026-12-16-00_cxx20-migration.md`, Phase 2):
  - The byte order of the binary game logs (v1-v3) and the player parameters is converted by the functions based on `std::endian`
    (`rcsc/rcg/detail/byteorder.h`, not installed), instead of `htons`, `ntohs`, `htonl` and `ntohl`.
    The files of `rcsc/rcg`, `rcsc/common/player_param.cpp` and `rcg2txt` no longer include `<arpa/inet.h>`, `<netinet/in.h>` or `<windows.h>`.
    The sockets (`rcsc/net`) still use them.
  - `M_PI` is replaced by `std::numbers::pi` (e.g. `rcsc/geom/sector_2d.h`, which is installed, includes `<numbers>`). The values are the same.
  - Fixed `rcsc::rcg::UInt32`, which was `std::int32_t` by mistake. It is `std::uint32_t` now. It is used only by `ShowInfoT::time_` and `ShowInfoT::stime_`.
    The rcg parsers reject a show whose time or stime is negative (text: `Illegal show info time`, JSON: the show is skipped).
  - Fixed the conversions of the binary game logs in `rcsc/rcg/util.cpp`:
    - `convert( const pos_t &, PlayerT & )` (reading v1 and v2) read a negative angle as an unsigned value, e.g. -90 as 65446.
      The angles of the players read from the game logs v1 and v2 are now correct.
    - `convert( const pos_t &, player_t & )` (v1, v2 to v3) converted the angle in degree with the scale of the positions, not into radian.
    - `convert()` from `ShowInfoT` to `showinfo_t2` and `short_showinfo_t2` (writing v3) wrote the velocity x of the ball as its velocity y.
      The game logs v3 written by `rcgverconv` and the other tools now have the correct velocity y of the ball.
  - Tests: added the unit test `run_test_rcg_byteorder` (`rcsc/rcg`, CMake and Autotools).
    `test/compare_rcg_output.sh` also compares the outputs of v3 and v2, and their conversions back into v6.
- (2026-12-16) The features of C++20 (`docs/plan/2026-12-16-00_cxx20-migration.md`, Phase 3):
  - `rcsc::GameTime` has the defaulted `operator==` and `operator<=>` of C++20, instead of the six comparison operators (`==`, `!=`, `<`, `<=`, `>`, `>=`).
    They compare the cycle and then the stopped cycle as before, and the comparisons are written as before.
    A program that calls the operators as functions, e.g. `rcsc::operator<( a, b )`, has to compare them as `a < b` instead.
  - The prefix and suffix comparisons of strings use `starts_with()` and `ends_with()`, e.g. the dispatch of the server messages in `PlayerAgent`, `CoachAgent` and `TrainerAgent`.
    `std::set::contains()`, `std::erase()` and `std::erase_if()` are also used. The behavior does not change,
    except for the next item and that `rcgrenameteam` and `rcgverconv` no longer throw `std::out_of_range` for an output file name shorter than 3 characters.
  - Two comparisons that did not match the length of their strings are fixed:
    the v3 formation parser accepts the line `End Samples` followed by other characters such as spaces (it failed to parse such a file before),
    and `tableprinter` accepts `--type` by its prefix, as it does the other options.
  - The text formation parsers (v1, v2, v3, static and CSV) read the files with CRLF line endings, as the files with LF.
    They failed to parse such a file before, or, in the CSV format, read the last role name and type with `\r`.
  - The v1 formation parser trains the formation when the data end with the line `End`, as at the end of the file.
    It returned without training before, and the positions of such a formation were invalid.
  - `rcsc::CoachVisualSensor` skips the head of the visual messages (`(see_global `, `(see ` and `(ok look `) by the right length,
    and does not parse the other messages. The conditions were inverted; the visual messages were read correctly, but the other messages were also parsed.
  - Tests: added the unit tests `run_test_game_time` (`rcsc/time`) and `run_test_coach_visual_sensor` (`rcsc/coach`) (CMake and Autotools),
    and the tests of the line `End Samples` and of the CRLF line endings to `run_test_formation`.
- (2026-12-17, 2026-12-18) The idioms of C++11 to C++17 (`docs/plan/2026-12-16-00_cxx20-migration.md`, Phase 4):
  - `nullptr` instead of `NULL` (and of `0` as a null pointer), e.g. the default arguments `const char * color = nullptr` of `rcsc::Logger`.
  - Type aliases by `using` instead of `typedef`, in the public header files too. The names and the types do not change.
  - `noexcept` instead of `throw()` (`rcsc::gzfilebuf::close()`). They mean the same since C++17.
  - `std::make_shared` and `std::make_unique` instead of the smart pointers made by `new`.
  - Removed an unused include of Boost (`boost/algorithm/string.hpp`) and the commented-out lines of Boost.
  - (2026-12-18) The objects owned by raw pointers are held by `std::unique_ptr` (or `std::optional`, `std::vector`):
    the pimpl of `rcsc::DebugClient` and `rcsc::CoachDebugClient`, the parameter maps of `PlayerConfig`, `CoachConfig` and `TrainerConfig`,
    the commands of `rcsc::ActionEffector`, the buffer of `rcsc::gzfilebuf`, and the bounding rectangle of `rcsc::VoronoiDiagram`.
    The types of these private members in the public header files change, and the getters (e.g. `ActionEffector::bodyCommand()`) still return raw pointers.
    Programs built with an older librcsc have to be rebuilt.
  - (2026-12-18) Removed `rcsc::gzfilterstream`, `gzifilterstream` and `gzofilterstream` (`rcsc/gz/gzfilterstream.h`), which were used by no program,
    and could not read back a finished stream, nor finish reading without compression. Use the filters of Boost.Iostreams or the like instead.
  - (2026-12-18) Fixed bugs:
    `ActionEffector::queuedNextSelfBody()` added the rotation of the dash of the two legs when the body command was a turn, not a dash.
    The consumed stamina of the dash of the two legs (the power by `ActionEffector::getDashInfo( &accel, &power )`) was calculated by a wrong expression,
    and is calculated as rcssserver does.
    The parsers of rcg v2 and v3 read out of range (length 0) or threw an exception (negative length) for a broken message record, and they reject it now.
  - (2026-12-18) Lambdas instead of `std::bind` in the clang parser, and range-based for loops where the iterator is only dereferenced.
    `rcsc::GameTime::operator<=>` writes its return type `std::strong_ordering` (no change of the behavior).
  - Tests: added the test of the length of the message records of rcg v2 and v3 to `run_test_rcg_parser`.
- (2026-12-18) `static constexpr` constants (`docs/plan/2026-12-16-00_cxx20-migration.md`, Phase 5):
  - The constants fixed by their definition and the sentinel values are `static constexpr` in the header files, so they can be used in constant expressions:
    `rcsc::AngleDeg::PI`, `TWO_PI`, `DEG2RAD` and `RAD2DEG` (`rcsc/geom/angle_deg.h` includes `<numbers>`),
    `ERROR_VALUE` of `rcsc::Vector2D`, `Line2D` and `AudioCodec`, `rcsc::Intercept::MIN_VALUE`, `rcsc::VisualSensor::DIST_ERR` and `DIR_ERR`,
    `rcsc::CLangUnumSet::All`, `rcsc::WorldModel::DIST_TOO_FAR` and `DIR_STEP`, and `rcsc::ObjectTable::SERVER_EPS`.
    The values do not change.
  - The constants that were already initialized in the class (the log levels of `rcsc::Logger`, `MAX_LINE` etc. of `rcsc::DebugClient` and `rcsc::CoachDebugClient`)
    are `static constexpr` too.
  - The tuning values (e.g. `Vector2D::EPSILON`, `FormationData::PRECISION`, `ViewGridMap::GRID_LENGTH`) and the default values of rcssserver
    (`ServerParam` and `PlayerParam`) are still defined in the source files, so that changing them does not require recompiling the programs using librcsc.
  - The 14 constants above that were defined in the source files no longer have symbols in `librcsc.so`.
    Programs built with an older librcsc have to be rebuilt.
  - Removed `rcsc::ViewGridMap::GRID_RADIUS2`, which was declared but never defined (a program using it could not be linked).
- (2026-12-19) The checks of configure.ac and CMake, and the API documents (`docs/plan/2026-12-16-00_cxx20-migration.md`, Phase 6):
  - `configure.ac` checks only what the sources use. Removed the unused checks (e.g. `fcntl.h`, `sys/time.h`, `socklen_t`, `AC_FUNC_MALLOC`,
    `AC_C_INLINE`, and `floor`, `gettimeofday`, `select` etc. of `AC_CHECK_FUNCS`), the commented-out lines,
    and `AC_PROG_CC`, `AC_PROG_CPP`, `AC_PROG_LN_S` and `AC_PROG_MAKE_SET` (there are no C sources;
    libtool and automake check the C compiler, `ln -s` and `make`, so a C compiler is still needed).
    The macros used by the sources are defined as before.
  - The CMake build checks the same set: removed the checks of `windows.h`, `fcntl.h`, `sys/time.h`, `gettimeofday` and `select`,
    and added the check of `sys/types.h` (`HAVE_SYS_TYPES_H`, used by `rcsc/net`, was not defined by the CMake build).
  - Fixed the check of Doxygen in `configure.ac`: without Doxygen, configure printed a shell error (`doxygen: command not found`).
  - The CMake build has the target `doc`, which generates the API documents in `build/doc` as `make doc` of the Autotools build does
    (`./cmake-helper.sh doc` or `cmake --build build --target doc`). Doxygen and Graphviz are found when librcsc is configured.
    Without Doxygen, `doc` (and `make doc`) fails with a message; `make doc` did nothing before.
    `make doc` generates the documents again even if `doc` exists; it did nothing the second time before.
  - Fixed `#ifdef HAVE_CONFIG` (for `HAVE_CONFIG_H`) in 11 files of `rcsc/geom`, which did not include `config.h`.
  - Tests: `test/check_config_macros.sh` checks that `config.h` defines the `HAVE_` macros used by the sources
    (run by the CI for both builds; see `docs/build.md`).
- (2026-12-21) The destination of the online clients (`docs/plan/2026-12-21-00_maintenance.md`, Phase 1, Issue #135):
  - Fixed the online coach that sometimes sent its first commands (e.g. the tiles of the team graphic) to the initial port of rcssserver,
    which rejected all of them by `(error only_init_allowed_on_init_port)`.
    The coach decided its action by the timeout before the reply to the init command arrived.
    `rcsc::CoachAgent` no longer decides its action or sends `check_ball` by the timeout before the reply to the init command;
    it still gives up the server after `server_wait_seconds`.
  - `rcsc::OnlineClient` (the players, the coach and the trainer) no longer changes the destination of its messages back to the initial port
    when it receives a message from there (such as the error above). It sends the messages to the initial port given to `connectTo()`
    until a message arrives from the port dedicated to the client, and to that port after that.
  - The data members of `rcsc::OnlineClient` changed. Programs built with an older librcsc have to be rebuilt.
  - Tests: added `run_test_online_client` and `run_test_coach_agent`, which use UDP sockets on 127.0.0.1 as the server.
- (2026-12-21) The paths and the symbols in `librcsc.so` (`docs/plan/2026-12-21-00_maintenance.md`, Phase 2, Issue #136):
  - `librcsc.so` built by CMake no longer contains the absolute path of the source tree (e.g. the home directory of the machine where it was built).
    `__FILE__`, used in the debug logs, is now the path from the directory of each library (e.g. `convex_hull.cpp`), as in the Autotools build,
    by `-fmacro-prefix-map` (GCC 8 or later, Clang 10 or later). The debug information keeps the absolute paths.
    The debug log lines of the CMake build are shorter and the same as those of the Autotools build.
  - The installed headers `rcsc/player/free_message.h` and `rcsc/common/free_message_parser.h` no longer use `__FILE__`,
    which put the path of the installed header into the programs using librcsc. Their error messages start with the class and function names instead.
  - `librcsc.so` no longer exports the symbols of the bundled simdjson (about 170 symbols), which could collide with another version of simdjson
    used by a program using librcsc. The API of `rcsc::rcg::ParserSimdJSON` is exported as before.
    Programs built with an older librcsc have to be rebuilt if they used the symbols of simdjson through librcsc (no known program does).
  - Tests: `test/check_library_contents.sh` checks both (run by the CI for both builds; see `docs/build.md`).
- (2026-12-22) The predicates by reference, and the deprecated evaluators (`docs/plan/2026-12-21-00_maintenance.md`, Phase 3, Issue #137):
  - The player predicates can be given by reference, so temporary objects can be given without `new`:
    ```cpp
    wm.getPlayers( TeammatePlayerPredicate( wm ) );
    wm.getPlayers( result, TeammatePlayerPredicate( wm ) );
    wm.countPlayer( AndPlayerPredicate( TeammatePlayerPredicate( wm ),
                                        XCoordinateBackwardPlayerPredicate( 0.0 ) ) );
    ```
    - `rcsc::WorldModel::getPlayers()` and `countPlayer()` take `const PlayerPredicate &`.
    - `rcsc::AndPlayerPredicate` and `OrPlayerPredicate` take two or more predicates by reference, and `NotPlayerPredicate` takes one.
      They keep the copies made by `clone()`.
    - The forms taking `std::shared_ptr< const PlayerPredicate >` are kept.
  - The forms taking a predicate by raw pointer, which delete the predicate, are deprecated (`[[deprecated]]`), and will be removed in a later version.
    They work as before, with a warning that shows the new form.
    In helios-base and helios, 1 and 7 calls use them (helios-base/helios-base#51, helios-base/helios#856).
  - The player evaluators (`rcsc/player/player_evaluator.h`: `rcsc::PlayerEvaluator`, its 6 derived classes, and `rcsc::PlayerEvaluatorComparator`)
    are deprecated, and will be removed in a later version. Use a lambda instead, e.g.
    ```cpp
    // the minimum distance from the point (players must not be empty)
    std::ranges::min( players | std::views::transform( [&]( const AbstractPlayerObject * p ) { return p->pos().dist( point ); } ) );
    // whether a player is within 1.5 from the point
    std::ranges::any_of( players, [&]( const AbstractPlayerObject * p ) { return p->pos().dist( point ) < 1.5; } );
    // sort the players by the distance from the point
    std::ranges::sort( players, {}, [&]( const AbstractPlayerObject * p ) { return p->pos().dist( point ); } );
    ```
    Including `rcsc/player/player_evaluator.h` alone does not warn, but the file will be removed. Remove the `#include` if it is not used.
  - Removed `rcsc::AbstractPlayerObject::get_minimum_evaluation()` and `get_maximum_evaluation()`, which took an evaluator by raw pointer
    and were used nowhere (helios-base and helios have their own functions of the same name).
  - `rcsc::CoachWorldState` holds its players by value (`rcsc::CoachPlayerObject::List`, a `std::list` as `rcsc::PlayerObject::List`),
    instead of the raw pointers deleted by its destructor. `allPlayers()`, `teammates()` and the others are not changed.
  - Removed `rcsc::CoachPlayerObject::clone()`, which returned a raw pointer to be deleted by the caller and is no longer used.
    Copy the object instead.
  - The data members of `rcsc::CoachWorldState` changed. Programs built with an older librcsc have to be rebuilt.
  - Tests: added `run_test_player_predicate` and `run_test_coach_world_state`.
- (2026-12-23) The options, `gzread_file()`, and the default values of the rcg parameters (`docs/plan/2026-12-21-00_maintenance.md`, Phase 4):
  - `rcsc::ParamMap` accepts an option of `std::vector< std::string >`, which may be given more than once.
    Each value is appended in the order of appearance (from the config files and the command line), and the values already in the vector are kept:
    ```cpp
    std::vector< std::string > files;
    param_map.add()( "file", "f", &files, "the files (more than once)" );
    // --file a.rcg -f b.rcg --file=c.rcg  ->  { "a.rcg", "b.rcg", "c.rcg" }
    ```
    `printHelp()` and `printValues()` print the values separated by commas.
    The type `rcsc::ParamEntity::ValuePtr` (a `std::variant`) has the new alternative. Programs built with an older librcsc have to be rebuilt.
  - `rcsc::gzread_file()` returns false for a path that is not a regular file (e.g. a directory), and no longer throws an exception.
    For a directory, the size got by `seekg()` and `tellg()` was huge on ext4, and `std::length_error` or `std::bad_alloc` was thrown.
  - The default values of `rcsc::rcg::ServerParamT`, `PlayerParamT` and `PlayerTypeT`, used when a game log does not have the parameter,
    are those of rcssserver 19 (33 of `ServerParamT`, 8 of `PlayerParamT` and 4 of `PlayerTypeT`;
    e.g. `player_speed_max` 1.05, `stamina_max` 8000, `back_dash_rate` 0.7, `max_catch_angle` 90, and `dash_power_rate` 0.006 of the default player type,
    which was 0.06 by mistake). `rcsc::ServerParam` already had these values.
  - Tests: added `run_test_param_map`, and the tests of a directory to `run_test_gzread_file` and of the default values to `run_test_rcg_types`.
- (2026-12-23) The old files, the example programs, `close()` of the gzip streams, and the API documents (`docs/plan/2026-12-21-00_maintenance.md`, Phase 5):
  - Removed the old files that were not built nor installed: `rcsc/coach/clang_manager.*`, `cycle_data.*`, `player_change_state.*`, `soccer_adviser.h`,
    `rcsc/common/soccer_condition.*`, `rcsc/geom/segment_intersection.*`, `test_qhull_delaunay.cpp`, `test_qhull_voronoi.cpp`,
    `rcsc/player/action_types.h`, `ball_state.*`, and `rcsc/rcsc.h`.
    `rcsc/player/intercept_simulator_self_v7.*` and `intercept_simulator_self_v13.*` were moved to `obsolete/` for reference (not built).
  - The example programs in `example/` are rewritten for the current API (`rcsc::rcg::Parser`, `rcsc::rcg::Handler`, `rcsc::gzread_file()`,
    the gzip streams and `rcsc::ParamMap`), and built by `-DLIBRCSC_BUILD_EXAMPLES=ON` (CMake) or `--enable-example` (Autotools).
    The CI builds them. See "Example programs" in `docs/build.md`.
  - `rcsc::gzfilebuf::close()` returns `this` on success, as `std::basic_filebuf::close()`.
    It returned `nullptr` always, so `rcsc::gzofstream::close()` and `rcsc::gzifstream::close()` set the failbit even on success.
    Now the failbit is set only if writing the buffer or closing the file fails, or if the stream is not opened.
  - The API documents (Doxygen) no longer include the bundled simdjson, and the mistakes in the documents
    (e.g. unknown commands, wrong parameter names, and the protocol formats taken as HTML tags) are fixed.
    The obsolete tags are removed from `Doxyfile.in`. The warnings of Doxygen 1.9.8 decreased from 2571 to 1325
    (the members without documents, and two about the settings).
  - Tests: added `run_test_gzfstream`.
- (2026-12-25) The version of librcsc has a date, and the programs using librcsc can check it when they are built
  (`docs/plan/2026-12-24-00_version-check.md`, Phase 1):
  - The version is changed from the year (`2026`) to `YYYYMMDD.NN`, a date and the number of the version in the day (e.g. `20261225.01`).
    `rcsc::version()`, `librcsc-config --version`, pkg-config, and the CMake package have this version.
    It is newer than `2026`, so the existing requests such as `find_package(librcsc 2026 CONFIG)` are still satisfied.
  - `rcsc/version.h` defines `RCSC_VERSION_NUMBER` (the integer `YYYYMMDDNN`) and `RCSC_VERSION_STRING` (`"YYYYMMDD.NN"`):
    ```cpp
    #include <rcsc/version.h>
    #if RCSC_VERSION_NUMBER < 2026122501
    #error "librcsc 20261225.01 or later is required"
    #endif
    ```
    The older librcsc without the macros is also rejected by this check.
    See "Checking the version" in `docs/build.md` for `configure.ac`, CMake, and pkg-config.
  - The version is written only in `VERSION.txt`, which both builds read. `rcsc/version.h` is generated from `rcsc/version.h.in`
    in the build directory. The names and the functions in the header file are not changed, and neither are the ABI and SOVERSION.
  - Tests: added `installed_version` (`./cmake-helper.sh check-version PREFIX` for librcsc installed anywhere),
    and the check of the requested version to `find_package`.
- (2026-12-25) The version is raised in every pull request that changes the library
  (`docs/plan/2026-12-24-00_version-check.md`, Phase 2):
  - `bump-version.sh` raises the version in `VERSION.txt`, and changes `## Unreleased` of this file to the heading of the new version.
  - The CI checks by `test/check_version_bump.sh` that the version is raised when the library is changed, and that it is never decreased.
  - The new document `docs/versioning.md` describes when and how to raise the version.
  - Tests: added `version_scripts`, the test of the two scripts.

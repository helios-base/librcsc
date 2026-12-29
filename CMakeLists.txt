cmake_minimum_required(VERSION 3.16)

# The version is written only in VERSION.txt, which configure.ac also reads.
# It is YYYYMMDD.NN, a date and the number of the version in the day (from 01), so
# the integer YYYYMMDDNN is made only by removing the dot. CMake is run again when
# VERSION.txt is changed.
# NOTE: The file must not be named VERSION. On a case-insensitive file system,
# it would be read instead of the standard header <version>, because the top
# source directory is in the include path.
# (docs/plan/2026-12-24-00_version-check.md S1, S4, D7)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/VERSION.txt" RCSC_VERSION_STRING)
string(STRIP "${RCSC_VERSION_STRING}" RCSC_VERSION_STRING)
if(NOT RCSC_VERSION_STRING MATCHES
    "^[0-9][0-9][0-9][0-9](0[1-9]|1[0-2])(0[1-9]|[12][0-9]|3[01])\\.(0[1-9]|[1-9][0-9])$")
  message(FATAL_ERROR "The version in VERSION.txt must be YYYYMMDD.NN "
    "(a date and a number, e.g. 20270105.01): ${RCSC_VERSION_STRING}")
endif()
string(REPLACE "." "" RCSC_VERSION_NUMBER "${RCSC_VERSION_STRING}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/VERSION.txt")

project(librcsc VERSION ${RCSC_VERSION_STRING} LANGUAGES CXX)

# The SOVERSION is the version of the protocol of rcssserver, and is not changed
# for the changes of librcsc (docs/versioning.md "SOVERSION").
# NOTE: Update -version-info in rcsc/Makefile.am at the same time.
set(LIBRCSC_SOVERSION 20)
set(LIBRCSC_BUILDVERSION ${LIBRCSC_SOVERSION}.0.0)

# compiler options: C++20 without the GNU extensions (-std=c++20), as the
# Autotools build. Because CMAKE_CXX_STANDARD is set, -std=c++20 is added even
# if the default mode of the compiler is gnu++20 or later (checked by
# test/check_cxx_standard.sh in the CI).
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Build type" FORCE)
endif()

# install destination: ~/.local by default
# (~/.local/bin is in PATH on Ubuntu, and the other programs such as
# soccerwindow2 and helios-base search ~/.local for librcsc).
# A build directory configured before keeps its value in the cache.
if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
  set(CMAKE_INSTALL_PREFIX "$ENV{HOME}/.local" CACHE PATH "Install destination path" FORCE)
endif()
include(GNUInstallDirs)
# the directory of the CMake package configuration files
set(LIBRCSC_CONFIG_INSTALL_DIR ${CMAKE_INSTALL_LIBDIR}/cmake/librcsc)

# Embed the relative path from the installed programs to librcsc (RPATH), so
# that LD_LIBRARY_PATH is not needed to run them, as in the Autotools build.
# The relative path also works when the prefix is changed at the installation.
if(NOT WIN32)
  file(RELATIVE_PATH _librcsc_bin_to_lib
    "${CMAKE_INSTALL_FULL_BINDIR}" "${CMAKE_INSTALL_FULL_LIBDIR}")
  if(APPLE)
    set(CMAKE_INSTALL_RPATH "@loader_path/${_librcsc_bin_to_lib}")
  else()
    set(CMAKE_INSTALL_RPATH "$ORIGIN/${_librcsc_bin_to_lib}")
  endif()
endif()

# Only the HAVE_ macros used by the sources (rcsc/net) are checked, the same set as configure.ac.
# (docs/plan/2026-12-16-00_cxx20-migration.md S9)

# check header files
include(CheckIncludeFileCXX)
check_include_file_cxx("arpa/inet.h" HAVE_ARPA_INET_H)
check_include_file_cxx("netdb.h" HAVE_NETDB_H)
check_include_file_cxx("netinet/in.h" HAVE_NETINET_IN_H)
check_include_file_cxx("sys/socket.h" HAVE_SYS_SOCKET_H)
check_include_file_cxx("sys/types.h" HAVE_SYS_TYPES_H)
check_include_file_cxx("unistd.h" HAVE_UNISTD_H)

# check funcs
include(CheckCXXSymbolExists)
check_cxx_symbol_exists(inet_addr arpa/inet.h HAVE_INET_ADDR)
check_cxx_symbol_exists(getaddrinfo netdb.h HAVE_GETADDRINFO)
check_cxx_symbol_exists(gethostbyname netdb.h HAVE_GETHOSTBYNAME)
check_cxx_symbol_exists(socket sys/socket.h HAVE_SOCKET)

# boost (header-only)
# Boost 1.70 or later provides BoostConfig.cmake, so the config mode is used
# regardless of the CMake version (the FindBoost module is not used).
find_package(Boost 1.70 CONFIG REQUIRED)

# zlib (optional, as in the Autotools build)
find_package(ZLIB)
if(ZLIB_FOUND)
  set(HAVE_LIBZ TRUE)
endif()

# threads: the rcg parser parses the lines of a game log in parallel (std::thread)
find_package(Threads REQUIRED)

# libdeflate (optional): decompresses gzip files faster than zlib (rcsc::gzread_file()).
# find_path/find_library are used, because older distributions (e.g. Ubuntu 22.04)
# do not provide the CMake package of libdeflate.
option(ENABLE_LIBDEFLATE "Use libdeflate to decompress gzip files, if it is found" ON)
set(HAVE_LIBDEFLATE FALSE)
if(ENABLE_LIBDEFLATE)
  find_path(LIBDEFLATE_INCLUDE_DIR libdeflate.h)
  find_library(LIBDEFLATE_LIBRARY NAMES deflate libdeflate)
  if(LIBDEFLATE_INCLUDE_DIR AND LIBDEFLATE_LIBRARY)
    set(HAVE_LIBDEFLATE TRUE)
  endif()
endif()

# generate config.h (used only to build librcsc, not installed)
configure_file(
  ${PROJECT_SOURCE_DIR}/cmake-config.h.in
  ${PROJECT_BINARY_DIR}/config.h
  )

# generate rcsc/version.h, which has RCSC_VERSION_NUMBER and RCSC_VERSION_STRING (installed)
# (docs/plan/2026-12-24-00_version-check.md S2, S3)
configure_file(
  ${PROJECT_SOURCE_DIR}/rcsc/version.h.in
  ${PROJECT_BINARY_DIR}/rcsc/version.h
  @ONLY
  )

# the settings to build librcsc and its programs (not exported):
# config.h, the include directories, and the warning options.
# The build directory is searched first, so that config.h and rcsc/version.h
# generated by CMake are used even if the source directory has those made by the
# Autotools build configured in the source directory. (Link this target before rcsc.)
add_library(rcsc_build_settings INTERFACE)
target_compile_definitions(rcsc_build_settings INTERFACE HAVE_CONFIG_H)
target_include_directories(rcsc_build_settings INTERFACE
  ${PROJECT_BINARY_DIR}
  ${PROJECT_SOURCE_DIR}
  )
target_compile_options(rcsc_build_settings INTERFACE
  "$<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-W;-Wall>"
  )

# __FILE__ is the path from the directory of the target (e.g. convex_hull.cpp
# for rcsc_geom), as in the Autotools build, instead of the absolute path in
# the source tree, so that librcsc.so and the programs do not contain the path
# of the machine where they were built. A header file out of the directory of
# the target gets the path from the top of the source tree (e.g.
# rcsc/player/free_message.h). When both mappings match, GCC uses the last one
# (and older Clang the longest one). SOURCE_DIR is that of the target linking
# rcsc_build_settings. The debug information keeps the absolute paths.
# (docs/plan/2026-12-21-00_maintenance.md 4.2, S4)
include(CheckCXXCompilerFlag)
check_cxx_compiler_flag(-fmacro-prefix-map=/a=b LIBRCSC_HAVE_MACRO_PREFIX_MAP)
if(LIBRCSC_HAVE_MACRO_PREFIX_MAP)
  target_compile_options(rcsc_build_settings INTERFACE
    "-fmacro-prefix-map=${PROJECT_SOURCE_DIR}/="
    "-fmacro-prefix-map=$<TARGET_PROPERTY:SOURCE_DIR>/="
    )
endif()

# tests (run by "ctest" in the build directory, or "./cmake-helper.sh test")
# The unit tests in rcsc/ need CppUnit, found by pkg-config. Without CppUnit,
# they are not built, and the other tests (test/) are built.
option(BUILD_TESTING "Build the tests" ON)
set(LIBRCSC_UNIT_TESTS OFF)
if(BUILD_TESTING)
  enable_testing()
  find_package(PkgConfig QUIET)
  if(PkgConfig_FOUND)
    pkg_check_modules(CPPUNIT IMPORTED_TARGET cppunit>=1.12.0)
  endif()
  if(TARGET PkgConfig::CPPUNIT)
    set(LIBRCSC_UNIT_TESTS ON)
  else()
    message(STATUS "CppUnit is not found: the unit tests are not built "
      "(install CppUnit, e.g. libcppunit-dev on Ubuntu, to build them).")
  endif()
endif()

# Run the unit tests with librcsc in the build tree. LD_LIBRARY_PATH is
# searched before the library path recorded in the test programs (RUNPATH), so
# an installed librcsc in LD_LIBRARY_PATH (e.g. ~/.local/lib) would be tested
# instead, and the test programs could crash if its ABI is different.
function(librcsc_set_unit_test_environment)
  set_tests_properties(${ARGN} PROPERTIES
    ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:rcsc>")
endfunction()

# example programs in example/ (not installed), as --enable-example of the
# Autotools build. (docs/plan/2026-12-21-00_maintenance.md 4.5, S13)
option(LIBRCSC_BUILD_EXAMPLES "Build the example programs in example/" OFF)

# Doxygen and Graphviz (dot), optional: the API documents are generated by the
# target "doc" with Doxyfile (see below), as by "make doc" of the Autotools build.
# (docs/plan/2026-12-16-00_cxx20-migration.md D23)
find_program(DOXYGEN_EXECUTABLE doxygen)
find_program(DOT_EXECUTABLE dot)
mark_as_advanced(DOXYGEN_EXECUTABLE DOT_EXECUTABLE)

# check the settings
message(STATUS "Build settings:")
message(STATUS "  BUILD_TYPE=${CMAKE_BUILD_TYPE}")
message(STATUS "  INSTALL_PREFIX=${CMAKE_INSTALL_PREFIX}")
message(STATUS "  BUILD_TESTING=${BUILD_TESTING} (unit tests: ${LIBRCSC_UNIT_TESTS})")
message(STATUS "  LIBRCSC_BUILD_EXAMPLES=${LIBRCSC_BUILD_EXAMPLES}")
if(HAVE_LIBDEFLATE)
  message(STATUS "  libdeflate: ${LIBDEFLATE_LIBRARY} (gzip files are decompressed with libdeflate)")
elseif(ENABLE_LIBDEFLATE)
  message(STATUS "  libdeflate: not found (gzip files are decompressed with zlib)")
else()
  message(STATUS "  libdeflate: disabled by ENABLE_LIBDEFLATE=OFF (gzip files are decompressed with zlib)")
endif()
if(DOXYGEN_EXECUTABLE)
  message(STATUS "  doxygen: ${DOXYGEN_EXECUTABLE} (the API documents are generated by the target doc)")
else()
  message(STATUS "  doxygen: not found (the API documents cannot be generated)")
endif()
if(DOT_EXECUTABLE)
  message(STATUS "  dot: ${DOT_EXECUTABLE} (the API documents have the graphs)")
else()
  message(STATUS "  dot: not found (the API documents have no graphs)")
endif()

# sub directories
add_subdirectory(rcsc)
add_subdirectory(src)
if(LIBRCSC_BUILD_EXAMPLES)
  add_subdirectory(example)
endif()
if(BUILD_TESTING)
  add_subdirectory(test)
endif()

# additional installation files
set(PACKAGE ${PROJECT_NAME})
set(VERSION ${librcsc_VERSION})
set(prefix ${CMAKE_INSTALL_PREFIX})
set(exec_prefix ${CMAKE_INSTALL_PREFIX})
set(libdir ${CMAKE_INSTALL_FULL_LIBDIR})
set(includedir ${CMAKE_INSTALL_FULL_INCLUDEDIR})
set(builddir ${CMAKE_BINARY_DIR})
set(top_srcdir ${PROJECT_SOURCE_DIR})
# Doxyfile: the graphs are drawn if Graphviz (dot) is found, as in the Autotools build
if(DOT_EXECUTABLE)
  set(HAVE_DOT YES)
else()
  set(HAVE_DOT NO)
endif()

configure_file(Doxyfile.in Doxyfile @ONLY)

# doc: cmake --build build --target doc (or ./cmake-helper.sh doc)
# generates the API documents in build/doc. It is not built by default.
# Without Doxygen, it fails with a message. (docs/plan/2026-12-16-00_cxx20-migration.md D23)
if(DOXYGEN_EXECUTABLE)
  add_custom_target(doc
    COMMAND ${DOXYGEN_EXECUTABLE} ${PROJECT_BINARY_DIR}/Doxyfile
    WORKING_DIRECTORY ${PROJECT_BINARY_DIR}
    COMMENT "Generating the API documents in ${builddir}/doc"
    VERBATIM
    )
else()
  add_custom_target(doc
    COMMAND ${CMAKE_COMMAND} -E echo
            "doxygen was not found when librcsc was configured. Install Doxygen, and configure again (e.g. ./cmake-helper.sh configure)."
    COMMAND ${CMAKE_COMMAND} -E false
    VERBATIM
    )
endif()

configure_file(librcsc-config.in librcsc-config @ONLY)
configure_file(librcscenv.in librcscenv @ONLY)
configure_file(librcsc.pc.in librcsc.pc @ONLY)

install(PROGRAMS
  ${CMAKE_CURRENT_BINARY_DIR}/librcsc-config
  ${CMAKE_CURRENT_BINARY_DIR}/librcscenv
  DESTINATION ${CMAKE_INSTALL_BINDIR}
  )

install(FILES
  ${CMAKE_CURRENT_BINARY_DIR}/librcsc.pc
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig
  )

# CMake package configuration files (lib/cmake/librcsc), with which the other
# CMake projects can use librcsc by
#   find_package(librcsc CONFIG REQUIRED)
#   target_link_libraries(<target> PRIVATE librcsc::rcsc)
# They are installed only by the CMake build, not by the Autotools build.
include(CMakePackageConfigHelpers)
install(EXPORT librcscTargets
  NAMESPACE librcsc::
  DESTINATION ${LIBRCSC_CONFIG_INSTALL_DIR}
  )
configure_package_config_file(
  ${PROJECT_SOURCE_DIR}/cmake/librcscConfig.cmake.in
  ${PROJECT_BINARY_DIR}/librcscConfig.cmake
  INSTALL_DESTINATION ${LIBRCSC_CONFIG_INSTALL_DIR}
  )
# The version is YYYYMMDD.NN (e.g. 20261225.01). A newer librcsc satisfies the
# request of an older version, e.g. find_package(librcsc 20261225.01) and
# find_package(librcsc 20261225) find librcsc 20270105.01. (The version was a year
# before, so 2026 is older than any version with a date.)
write_basic_package_version_file(
  ${PROJECT_BINARY_DIR}/librcscConfigVersion.cmake
  VERSION ${PROJECT_VERSION}
  COMPATIBILITY AnyNewerVersion
  )
install(FILES
  ${PROJECT_BINARY_DIR}/librcscConfig.cmake
  ${PROJECT_BINARY_DIR}/librcscConfigVersion.cmake
  DESTINATION ${LIBRCSC_CONFIG_INSTALL_DIR}
  )

# uninstall: cmake --build build --target uninstall
# (removes the files listed in install_manifest.txt of the build directory)
add_custom_target(uninstall
  COMMAND ${CMAKE_COMMAND}
          -DMANIFEST=${PROJECT_BINARY_DIR}/install_manifest.txt
          "-DPACKAGE_DIRS=${CMAKE_INSTALL_INCLUDEDIR}/rcsc$<SEMICOLON>${LIBRCSC_CONFIG_INSTALL_DIR}"
          -P ${PROJECT_SOURCE_DIR}/cmake/Uninstall.cmake
  COMMENT "Uninstalling ${PROJECT_NAME}"
  VERBATIM
  )

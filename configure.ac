#                                               -*- Autoconf -*-
# Process this file with autoconf to produce a configure script.

AC_PREREQ(2.65)
LT_PREREQ(2.2)
# The version is written only in VERSION.txt, which CMakeLists.txt also reads.
# m4_include() makes configure depend on VERSION.txt (configure is made again by
# "make" when VERSION.txt is changed), and adds VERSION.txt to the source tarball.
# (docs/plan/2026-12-24-00_version-check.md S4, D7)
AC_INIT([librcsc],m4_normalize(m4_include([VERSION.txt])),[akky@users.sourceforge.jp])

AC_CONFIG_SRCDIR([config.h.in])
AC_CONFIG_HEADERS([config.h])
AC_CONFIG_AUX_DIR([config])
AC_CONFIG_MACRO_DIR([m4])

AM_INIT_AUTOMAKE([gnu])

# it is necessary to check c++ header files.
AC_LANG([C++])

##################################################
# version: RCSC_VERSION_NUMBER and RCSC_VERSION_STRING in rcsc/version.h
##################################################

# The version is YYYYMMDD.NN, a date and the number of the version in the day (from
# 01), so the integer YYYYMMDDNN is made only by removing the dot.
# (docs/plan/2026-12-24-00_version-check.md S1)
AS_IF([echo "$PACKAGE_VERSION" | grep -E '^[[0-9]]{4}(0[[1-9]]|1[[0-2]])(0[[1-9]]|[[12]][[0-9]]|3[[01]])\.(0[[1-9]]|[[1-9]][[0-9]])$' >/dev/null],
      [],
      [AC_MSG_ERROR([*** the version in VERSION.txt must be YYYYMMDD.NN (a date and a number, e.g. 20270105.01): $PACKAGE_VERSION ***])])
RCSC_VERSION_STRING=$PACKAGE_VERSION
RCSC_VERSION_NUMBER=`echo "$PACKAGE_VERSION" | sed 's/\.//g'`
AC_SUBST([RCSC_VERSION_STRING])
AC_SUBST([RCSC_VERSION_NUMBER])

##################################################
# libtool settings
##################################################

LT_INIT([shared disable-static])
LT_LANG([C++])
AC_SUBST(LIBTOOL_DEPS)

##################################################
# Checks for programs.
##################################################

# There are no C sources. The C compiler, ln -s and make are checked by libtool
# and automake. (docs/plan/2026-12-16-00_cxx20-migration.md D20)
AC_PROG_CXX
AC_PROG_INSTALL

##################################################
# Checks for libraries.
##################################################

AC_CHECK_LIB([m], [cos],
             [LIBS="-lm $LIBS"],
             [AC_MSG_ERROR([*** -lm not found! ***])])
libz="yes"
AC_CHECK_LIB([z], [deflate],
             [AC_DEFINE([HAVE_LIBZ], [1],
                        [Define to 1 if you have the `z' library (-lz).])
              LIBS="-lz $LIBS"],
             [libz="no"])

# libdeflate (optional): decompresses gzip files faster than zlib (rcsc::gzread_file()).
# LIBDEFLATE_LIBS is used only to link librcsc and its unit tests (not added to LIBS).
AC_ARG_WITH([libdeflate],
            [AS_HELP_STRING([--without-libdeflate],
                            [do not use libdeflate to decompress gzip files (default: use it if it is found)])],
            [],
            [with_libdeflate=check])
have_libdeflate=no
LIBDEFLATE_LIBS=
AS_IF([test "x$with_libdeflate" != xno],
      [AC_CHECK_HEADER([libdeflate.h],
                       [AC_CHECK_LIB([deflate], [libdeflate_gzip_decompress_ex],
                                     [LIBDEFLATE_LIBS="-ldeflate"
                                      have_libdeflate=yes
                                      AC_DEFINE([HAVE_LIBDEFLATE], [1],
                                                [Define to 1 if you have libdeflate.])])])
       AS_IF([test "x$with_libdeflate" = xyes && test "x$have_libdeflate" != xyes],
             [AC_MSG_ERROR([*** libdeflate not found ***])])])
AC_SUBST([LIBDEFLATE_LIBS])
AS_IF([test "x$have_libdeflate" = xyes],
      [AC_MSG_NOTICE([gzip files are decompressed with libdeflate])],
      [AC_MSG_NOTICE([gzip files are decompressed with zlib (libdeflate is not used)])])

##################################################
# Checks for header files.
##################################################

AC_CHECK_HEADERS([arpa/inet.h],
                 break,
                 [AC_MSG_ERROR([*** arpa/inet.h not found ***])])
AC_CHECK_HEADERS([netinet/in.h],
                 break,
                 [AC_MSG_ERROR([*** netinet/in.h not found ***])])
AC_CHECK_HEADERS([netdb.h],
                 break,
                 [AC_MSG_ERROR([*** netdb.h not found ***])])
AC_CHECK_HEADERS([sys/socket.h],
                 break,
                 [AC_MSG_ERROR([*** sys/socket.h not found ***])])
AC_CHECK_HEADERS([unistd.h],
                 break,
                 [AC_MSG_ERROR([*** unistd.h not found ***])])

##################################################
# Checks for library functions.
##################################################

# used by rcsc/net/abstract_socket.cpp
AC_CHECK_FUNCS([inet_addr getaddrinfo gethostbyname socket])

##################################################
# check C++
##################################################

# C++20 without the GNU extensions: -std=c++20 is always added to CXX.
# (docs/plan/2026-12-16-00_cxx20-migration.md S2)
AX_CXX_COMPILE_STDCXX([20], [noext], [mandatory])

##################################################
# check boost
##################################################

# only the header-only libraries are used
AX_BOOST_BASE([1.70.0])
CPPFLAGS="$CPPFLAGS $BOOST_CPPFLAGS"

##################################################
# enable/disable unit test
##################################################

# CppUnit is found by pkg-config (cppunit.pc), because cppunit-config was
# removed in CppUnit 1.13.
PKG_PROG_PKG_CONFIG
AC_ARG_ENABLE(unit-test,
              AS_HELP_STRING([--enable-unit-test],[build unit test code. (default=no)]))
if test "x$enable_unit_test" = "xyes"; then
  AC_MSG_NOTICE(enabled unit test)
  PKG_CHECK_MODULES([CPPUNIT], [cppunit >= 1.12.0], [],
                    [AC_MSG_ERROR([*** CppUnit not found! ***])])
fi
AM_CONDITIONAL([UNIT_TEST], [test "x$enable_unit_test" = "xyes"])

##################################################
# enable/disable debug mode
##################################################

AC_ARG_ENABLE(debug,
              AS_HELP_STRING([--enable-debug],[turn on debugging. DEBUG is defined in preprocessor. (default=no)]))
if test "x$enable_debug" = "xyes"; then
  AC_MSG_NOTICE(enabled debug)
  CFLAGS="-DDEBUG $CFLAGS"
  CXXFLAGS="-DDEBUG $CXXFLAGS"
fi


##################################################
# enable/disable example code
##################################################

#example code
AC_ARG_ENABLE(example,
              AS_HELP_STRING([--enable-example],[build example code (default=no)]))
if test "x$enable_example" = "xyes"; then
  AC_MSG_NOTICE(enabled example build)
  AM_CONDITIONAL(BUILD_EXAMPLE, [test "1" = "1"])
else
  AM_CONDITIONAL(BUILD_EXAMPLE, [test "1" = "0"])
fi

##################################################
# check external tools
##################################################

# DOXYGEN is used by "make doc", and HAVE_DOT by Doxyfile.
# (docs/plan/2026-12-16-00_cxx20-migration.md D21)
AC_PATH_PROG([DOXYGEN], [doxygen])
AS_IF([test -z "$DOXYGEN"],
      [AC_MSG_NOTICE([doxygen not found])])
AC_CHECK_PROG([HAVE_DOT], [dot], [YES], [NO])

##################################################
# generated files
##################################################

AC_CONFIG_FILES([Doxyfile
                 librcsc.pc
                 librcsc.spec
                 librcsc-config
                 librcscenv
                 Makefile
                 rcsc/Makefile
                 rcsc/version.h
                 rcsc/ann/Makefile
                 rcsc/clang/Makefile
                 rcsc/color/Makefile
                 rcsc/geom/Makefile
                 rcsc/gz/Makefile
                 rcsc/monitor/Makefile
                 rcsc/net/Makefile
                 rcsc/param/Makefile
                 rcsc/rcg/Makefile
                 rcsc/time/Makefile
                 rcsc/util/Makefile
                 rcsc/common/Makefile
                 rcsc/player/Makefile
                 rcsc/formation/Makefile
                 rcsc/coach/Makefile
                 rcsc/trainer/Makefile
                 example/Makefile
                 src/Makefile],
                 [test -f librcsc-config && chmod +x librcsc-config
                  test -f librcscenv && chmod +x librcscenv])

AC_OUTPUT

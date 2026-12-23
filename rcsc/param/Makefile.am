## Process this file with automake to produce Makefile.in

noinst_LTLIBRARIES = librcsc_param.la
#lib_LTLIBRARIES = librcsc_param.la

librcsc_param_la_SOURCES = \
	cmd_line_parser.cpp \
	conf_file_parser.cpp \
	ini_parser.cpp \
	param_map.cpp \
	rcss_param_parser.cpp


librcsc_paramincludedir = $(includedir)/rcsc/param

##pkginclude_HEADERS
librcsc_paraminclude_HEADERS = \
	cmd_line_parser.h \
	conf_file_parser.h \
	ini_parser.h \
	param_map.h \
	param_parser.h \
	rcss_param_parser.h

librcsc_param_la_LDFLAGS = -version-info 3:0:0
#libXXXX_la_LDFLAGS = -version-info $(LT_CURRENT):$(LT_REVISION):$(LT_AGE)
#    1. Start with version information of `0:0:0' for each libtool library.
#
#    2. Update the version information only immediately before a public
#       release of your software.  More frequent updates are unnecessary,
#       and only guarantee that the current interface number gets larger
#       faster.
#
#    3. If the library source code has changed at all since the last
#       update, then increment REVISION (`C:R:A' becomes `C:r+1:A').
#
#    4. If any interfaces have been added, removed, or changed since the
#       last update, increment CURRENT, and set REVISION to 0.
#
#    5. If any interfaces have been added since the last public release,
#       then increment AGE.
#
#    6. If any interfaces have been removed since the last public release,
#       then set AGE to 0.

AM_CPPFLAGS = -I$(top_srcdir)
AM_CFLAGS = -Wall -W
AM_CXXFLAGS = -Wall -W
AM_LDFLAGS =

CLEANFILES = *~

if UNIT_TEST
TESTS = \
	run_test_param_map
endif

check_PROGRAMS = $(TESTS)

# the options of rcsc::ParamMap, e.g. the same option given more than once
# (docs/plan/2026-12-21-00_maintenance.md 4.4).
# librcsc.la is built after this directory. Link the convenience library of this directory.
run_test_param_map_SOURCES = test_param_map.cpp
run_test_param_map_CXXFLAGS = $(CPPUNIT_CFLAGS) -Wall -W
run_test_param_map_LDADD = \
	librcsc_param.la \
	$(CPPUNIT_LIBS)

#EXTRA_DIST =

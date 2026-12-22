## Process this file with automake to produce Makefile.in

noinst_LTLIBRARIES = librcsc_gz.la
#lib_LTLIBRARIES = librcsc_gz.la

librcsc_gz_la_SOURCES = \
	gzcompressor.cpp \
	gzfstream.cpp \
	gzread_file.cpp

librcsc_gzincludedir = $(includedir)/rcsc/gz

##pkginclude_HEADERS =
librcsc_gzinclude_HEADERS = \
	gzcompressor.h \
	gzfstream.h \
	gzread_file.h

librcsc_gz_la_LDFLAGS = -version-info 0:2:0
##libXXXX_la_LDFLAGS = -version-info $(LT_CURRENT):$(LT_REVISION):$(LT_AGE)
##    1. Start with version information of `0:0:0' for each libtool library.
##
##    2. Update the version information only immediately before a public
##       release of your software.  More frequent updates are unnecessary,
##       and only guarantee that the current interface number gets larger
##       faster.
##
##    3. If the library source code has changed at all since the last
##       update, then increment REVISION (`C:R:A' becomes `C:r+1:A').
##
##    4. If any interfaces have been added, removed, or changed since the
##       last update, increment CURRENT, and set REVISION to 0.
##
##    5. If any interfaces have been added since the last public release,
##       then increment AGE.
##
##    6. If any interfaces have been removed since the last public release,
##       then set AGE to 0.

AM_CPPFLAGS =
AM_CFLAGS = -Wall -W
AM_CXXFLAGS = -Wall -W
AM_LDFLAGS =

CLEANFILES = *~

if UNIT_TEST
TESTS = \
	run_test_gzread_file \
	run_test_gzfstream
endif

check_PROGRAMS = $(TESTS)

run_test_gzread_file_SOURCES = test_gzread_file.cpp
run_test_gzread_file_CXXFLAGS = $(CPPUNIT_CFLAGS) -Wall -W
run_test_gzread_file_LDADD = librcsc_gz.la $(LIBDEFLATE_LIBS) $(CPPUNIT_LIBS)

run_test_gzfstream_SOURCES = test_gzfstream.cpp
run_test_gzfstream_CXXFLAGS = $(CPPUNIT_CFLAGS) -Wall -W
run_test_gzfstream_LDADD = librcsc_gz.la $(LIBDEFLATE_LIBS) $(CPPUNIT_LIBS)

#EXTRA_DIST =

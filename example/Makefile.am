## example programs (not installed). Built with ./configure --enable-example.
## (docs/plan/2026-12-21-00_maintenance.md 4.5, S13)

if BUILD_EXAMPLE
EXAMPLE_PROGS = \
	test_result_writer \
	test_loader \
	test_gzifstream \
	test_gzofstream \
	test_param
endif

noinst_PROGRAMS = $(EXAMPLE_PROGS)

test_result_writer_SOURCES = \
	result_writer.cpp \
	result_writer_main.cpp
test_result_writer_LDADD = $(top_builddir)/rcsc/librcsc.la

test_loader_SOURCES = loader_main.cpp
test_loader_LDADD = $(top_builddir)/rcsc/librcsc.la

test_gzifstream_SOURCES = gzifstream_main.cpp
test_gzifstream_LDADD = $(top_builddir)/rcsc/librcsc.la

test_gzofstream_SOURCES = gzofstream_main.cpp
test_gzofstream_LDADD = $(top_builddir)/rcsc/librcsc.la

test_param_SOURCES = param_main.cpp
test_param_LDADD = $(top_builddir)/rcsc/librcsc.la

noinst_HEADERS = \
	result_writer.h

AM_CPPFLAGS = -I$(top_srcdir)
AM_CFLAGS = -Wall -W
AM_CXXFLAGS = -Wall -W
AM_LDFLAGS =

EXTRA_DIST = \
	test.conf \
	test.ini

CLEANFILES = *~

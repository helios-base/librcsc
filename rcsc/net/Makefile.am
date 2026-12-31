## Process this file with automake to produce Makefile.in

noinst_LTLIBRARIES = librcsc_net.la
#lib_LTLIBRARIES = librcsc_net.la

librcsc_net_la_SOURCES = \
	host_address.cpp \
	message_splitter.cpp \
	poll_wait.cpp \
	socket_util.cpp \
	tcp_connection.cpp \
	tcp_socket.cpp \
	udp_socket.cpp

librcsc_netincludedir = $(includedir)/rcsc/net

##pkginclude_HEADERS
librcsc_netinclude_HEADERS = \
	host_address.h \
	tcp_socket.h \
	udp_socket.h

# internal header files (not installed)
noinst_HEADERS = \
	detail/message_splitter.h \
	detail/poll_wait.h \
	detail/socket_util.h \
	detail/tcp_connection.h

librcsc_net_la_LDFLAGS = -version-info 0:1:0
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
	run_test_message_splitter
endif

check_PROGRAMS = $(TESTS)

# rcsc::MessageSplitter: the messages of TCP, split at the null characters
run_test_message_splitter_SOURCES = test_message_splitter.cpp
run_test_message_splitter_CXXFLAGS = $(CPPUNIT_CFLAGS) -Wall -W
run_test_message_splitter_LDADD = \
	librcsc_net.la \
	$(CPPUNIT_LIBS)

#EXTRA_DIST =

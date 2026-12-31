## Process this file with automake to produce Makefile.in

noinst_LTLIBRARIES = librcsc_common.la

librcsc_common_la_SOURCES = \
	abstract_client.cpp \
	audio_codec.cpp \
	audio_memory.cpp \
	heatmap.cpp \
	logger.cpp \
	offline_client.cpp \
	online_client.cpp \
	player_param.cpp \
	player_type.cpp \
	say_message_parser.cpp \
	server_param.cpp \
	soccer_agent.cpp \
	stamina_model.cpp \
	team_graphic.cpp

librcsc_commonincludedir = $(includedir)/rcsc/common

librcsc_commoninclude_HEADERS = \
	abstract_client.h \
	audio_codec.h \
	audio_memory.h \
	audio_message.h \
	free_message_parser.h \
	freeform_message.h \
	freeform_message_parser.h \
	heatmap.h \
	logger.h \
	offline_client.h \
	online_client.h \
	player_param.h \
	player_type.h \
	say_message.h \
	say_message_parser.h \
	server_param.h \
	soccer_agent.h \
	stamina_model.h \
	team_graphic.h

# used only by the unit tests (not installed)
noinst_HEADERS = \
	detail/test_support.h

AM_CPPFLAGS = -I$(top_srcdir)
AM_CFLAGS = -Wall -W
AM_CXXFLAGS = -Wall -W
AM_LDFLAGS =

CLEANFILES = *~

if UNIT_TEST
TESTS = \
	run_test_server_param \
	run_test_heatmap \
	run_test_logger \
	run_test_online_client \
	run_test_online_client_signal \
	run_test_online_client_tcp
endif

check_PROGRAMS = $(TESTS)

# librcsc.la is built after this directory. Link the convenience libraries used by ServerParam.
run_test_server_param_SOURCES = test_server_param.cpp
run_test_server_param_CXXFLAGS = $(CPPUNIT_CFLAGS) -Wall -W
run_test_server_param_LDADD = \
	librcsc_common.la \
	$(top_builddir)/rcsc/rcg/librcsc_rcg.la \
	$(top_builddir)/rcsc/param/librcsc_param.la \
	$(top_builddir)/rcsc/geom/librcsc_geom.la \
	$(CPPUNIT_LIBS)

# librcsc.la is built after this directory. Link the convenience library used by Heatmap.
run_test_heatmap_SOURCES = test_heatmap.cpp
run_test_heatmap_CXXFLAGS = $(CPPUNIT_CFLAGS) -Wall -W
run_test_heatmap_LDADD = \
	librcsc_common.la \
	$(top_builddir)/rcsc/geom/librcsc_geom.la \
	$(CPPUNIT_LIBS)

# the heatmaps written by rcsc::Logger.
# librcsc.la is built after this directory. Link the convenience libraries used by Logger.
run_test_logger_SOURCES = test_logger.cpp
run_test_logger_CXXFLAGS = $(CPPUNIT_CFLAGS) -Wall -W
run_test_logger_LDADD = \
	librcsc_common.la \
	$(top_builddir)/rcsc/time/librcsc_time.la \
	$(top_builddir)/rcsc/geom/librcsc_geom.la \
	$(CPPUNIT_LIBS)

# rcsc::OnlineClient: the destination of the messages, the loop of run(), and
# the UDP socket (UDP sockets on 127.0.0.1). A test uses a thread to send
# during the wait.
# librcsc.la is built after this directory. Link the convenience libraries used by
# OnlineClient, and librcsc_util.la for rcsc::copyright() used by SoccerAgent.
run_test_online_client_SOURCES = test_online_client.cpp
run_test_online_client_CXXFLAGS = $(CPPUNIT_CFLAGS) -Wall -W -pthread
run_test_online_client_LDFLAGS = -pthread
run_test_online_client_LDADD = \
	librcsc_common.la \
	$(top_builddir)/rcsc/net/librcsc_net.la \
	$(top_builddir)/rcsc/gz/librcsc_gz.la \
	$(top_builddir)/rcsc/param/librcsc_param.la \
	$(top_builddir)/rcsc/util/librcsc_util.la \
	$(CPPUNIT_LIBS)

# rcsc::OnlineClient::run() interrupted by a signal, in child processes (without CppUnit).
# The same libraries as run_test_online_client.
run_test_online_client_signal_SOURCES = test_online_client_signal.cpp
run_test_online_client_signal_CXXFLAGS = -Wall -W
run_test_online_client_signal_LDADD = \
	librcsc_common.la \
	$(top_builddir)/rcsc/net/librcsc_net.la \
	$(top_builddir)/rcsc/gz/librcsc_gz.la \
	$(top_builddir)/rcsc/param/librcsc_param.la \
	$(top_builddir)/rcsc/util/librcsc_util.la

# the TCP connection of rcsc::OnlineClient. The same libraries as run_test_online_client.
run_test_online_client_tcp_SOURCES = test_online_client_tcp.cpp
run_test_online_client_tcp_CXXFLAGS = $(CPPUNIT_CFLAGS) -Wall -W
run_test_online_client_tcp_LDADD = \
	librcsc_common.la \
	$(top_builddir)/rcsc/net/librcsc_net.la \
	$(top_builddir)/rcsc/gz/librcsc_gz.la \
	$(top_builddir)/rcsc/param/librcsc_param.la \
	$(top_builddir)/rcsc/util/librcsc_util.la \
	$(CPPUNIT_LIBS)

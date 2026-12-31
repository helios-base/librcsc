## Process this file with automake to produce Makefile.in

noinst_LTLIBRARIES = librcsc_common.la librcsc_common_asio.la

# Boost.Asio is compiled with the hidden visibility, so that librcsc.so does
# not export its symbols. Automake cannot give flags to one source file of a
# library, so it is a convenience library of its own, added to
# librcsc_common.la, as the bundled simdjson (rcsc/rcg/Makefile.am).
# client_transport_asio.cpp also defines BOOST_ASIO_DISABLE_VISIBILITY.
# (docs/plan/2026-12-30-00_net-asio.md D12, S22)
librcsc_common_asio_la_SOURCES = \
	client_transport_asio.cpp
librcsc_common_asio_la_CXXFLAGS = $(AM_CXXFLAGS) -fvisibility=hidden -fvisibility-inlines-hidden

librcsc_common_la_LIBADD = librcsc_common_asio.la

librcsc_common_la_SOURCES = \
	abstract_client.cpp \
	audio_codec.cpp \
	audio_memory.cpp \
	client_transport.cpp \
	client_transport_posix.cpp \
	heatmap.cpp \
	logger.cpp \
	message_splitter.cpp \
	offline_client.cpp \
	online_client.cpp \
	player_param.cpp \
	player_type.cpp \
	say_message_parser.cpp \
	server_param.cpp \
	soccer_agent.cpp \
	stamina_model.cpp \
	tcp_message_stream.cpp \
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

# not installed: the connection to the server (used in the library), and the
# helpers of the unit tests
noinst_HEADERS = \
	detail/client_transport.h \
	detail/message_splitter.h \
	detail/tcp_message_stream.h \
	detail/test_support.h

# -pthread: Boost.Asio (client_transport_asio.cpp) uses the threads library
AM_CPPFLAGS = -I$(top_srcdir)
AM_CFLAGS = -Wall -W
AM_CXXFLAGS = -Wall -W -pthread
AM_LDFLAGS = -pthread

CLEANFILES = *~

if UNIT_TEST
TESTS = \
	run_test_server_param \
	run_test_heatmap \
	run_test_logger \
	run_test_online_client \
	run_test_online_client_signal \
	run_test_message_splitter \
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

# rcsc::OnlineClient: the destination of the messages, and the loop of run()
# (UDP sockets on 127.0.0.1). A test uses a thread to send during the wait.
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
# The same libraries as run_test_online_client. -pthread for Boost.Asio in
# librcsc_common.la (AM_LDFLAGS gives it to the link).
run_test_online_client_signal_SOURCES = test_online_client_signal.cpp
run_test_online_client_signal_CXXFLAGS = -Wall -W -pthread
run_test_online_client_signal_LDADD = \
	librcsc_common.la \
	$(top_builddir)/rcsc/net/librcsc_net.la \
	$(top_builddir)/rcsc/gz/librcsc_gz.la \
	$(top_builddir)/rcsc/param/librcsc_param.la \
	$(top_builddir)/rcsc/util/librcsc_util.la

# rcsc::MessageSplitter: the messages of TCP, split at the null characters
run_test_message_splitter_SOURCES = test_message_splitter.cpp
run_test_message_splitter_CXXFLAGS = $(CPPUNIT_CFLAGS) -Wall -W
run_test_message_splitter_LDADD = \
	librcsc_common.la \
	$(CPPUNIT_LIBS)

# rcsc::OnlineClient over TCP (TCP sockets on 127.0.0.1), with the POSIX and
# the Boost.Asio implementations. The same libraries as run_test_online_client.
run_test_online_client_tcp_SOURCES = test_online_client_tcp.cpp
run_test_online_client_tcp_CXXFLAGS = $(CPPUNIT_CFLAGS) -Wall -W -pthread
run_test_online_client_tcp_LDFLAGS = -pthread
run_test_online_client_tcp_LDADD = \
	librcsc_common.la \
	$(top_builddir)/rcsc/net/librcsc_net.la \
	$(top_builddir)/rcsc/gz/librcsc_gz.la \
	$(top_builddir)/rcsc/param/librcsc_param.la \
	$(top_builddir)/rcsc/util/librcsc_util.la \
	$(CPPUNIT_LIBS)

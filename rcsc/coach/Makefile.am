## Process this file with automake to produce Makefile.in

noinst_LTLIBRARIES = librcsc_coach.la

librcsc_coach_la_SOURCES = \
	coach_agent.cpp \
	coach_audio_sensor.cpp \
	coach_ball_object.cpp \
	coach_command.cpp \
	coach_config.cpp \
	coach_debug_client.cpp \
	coach_intercept_predictor.cpp \
	coach_player_object.cpp \
	coach_visual_sensor.cpp \
	coach_world_model.cpp \
	coach_world_state.cpp \
	player_type_analyzer.cpp

librcsc_coachincludedir = $(includedir)/rcsc/coach

librcsc_coachinclude_HEADERS = \
	coach_agent.h \
	coach_audio_sensor.h \
	coach_ball_object.h \
	coach_command.h \
	coach_config.h \
	coach_debug_client.h \
	coach_intercept_predictor.h \
	coach_player_object.h \
	coach_visual_sensor.h \
	coach_world_model.h \
	coach_world_state.h \
	player_type_analyzer.h

AM_CPPFLAGS = -I$(top_srcdir)
AM_CFLAGS = -Wall -W
AM_CXXFLAGS = -Wall -W
AM_LDFLAGS =

CLEANFILES = *~

if UNIT_TEST
TESTS = \
	run_test_coach_visual_sensor \
	run_test_coach_agent \
	run_test_coach_world_state \
	run_test_coach_debug_client
endif

check_PROGRAMS = $(TESTS)

# the visual messages read by rcsc::CoachVisualSensor.
# librcsc.la is built after this directory. Link the convenience libraries used by CoachVisualSensor.
run_test_coach_visual_sensor_SOURCES = test_coach_visual_sensor.cpp
run_test_coach_visual_sensor_CXXFLAGS = $(CPPUNIT_CFLAGS) -Wall -W
run_test_coach_visual_sensor_LDADD = \
	librcsc_coach.la \
	$(top_builddir)/rcsc/common/librcsc_common.la \
	$(top_builddir)/rcsc/rcg/librcsc_rcg.la \
	$(top_builddir)/rcsc/param/librcsc_param.la \
	$(top_builddir)/rcsc/geom/librcsc_geom.la \
	$(CPPUNIT_LIBS)

# the decision timing of rcsc::CoachAgent before the reply to the init command,
# and the option --transport (a UDP or TCP socket on 127.0.0.1 acts as the server).
# librcsc.la is built after this directory. Link the convenience libraries used by CoachAgent.
# -pthread: Boost.Asio in librcsc_common.la
run_test_coach_agent_SOURCES = test_coach_agent.cpp
run_test_coach_agent_CXXFLAGS = $(CPPUNIT_CFLAGS) -Wall -W -pthread
run_test_coach_agent_LDFLAGS = -pthread
run_test_coach_agent_LDADD = \
	librcsc_coach.la \
	$(top_builddir)/rcsc/common/librcsc_common.la \
	$(top_builddir)/rcsc/clang/librcsc_clang.la \
	$(top_builddir)/rcsc/net/librcsc_net.la \
	$(top_builddir)/rcsc/gz/librcsc_gz.la \
	$(top_builddir)/rcsc/rcg/librcsc_rcg.la \
	$(top_builddir)/rcsc/param/librcsc_param.la \
	$(top_builddir)/rcsc/time/librcsc_time.la \
	$(top_builddir)/rcsc/geom/librcsc_geom.la \
	$(top_builddir)/rcsc/util/librcsc_util.la \
	$(CPPUNIT_LIBS)

# the shapes written by rcsc::CoachDebugClient (a UDP socket on 127.0.0.1 acts as the debug server).
# librcsc.la is built after this directory. Link the convenience libraries used by CoachDebugClient.
# -pthread: Boost.Asio in librcsc_common.la (linked from Phase 5 of
# docs/plan/2026-12-30-00_net-asio.md)
run_test_coach_debug_client_SOURCES = test_coach_debug_client.cpp
run_test_coach_debug_client_CXXFLAGS = $(CPPUNIT_CFLAGS) -Wall -W -pthread
run_test_coach_debug_client_LDFLAGS = -pthread
run_test_coach_debug_client_LDADD = \
	librcsc_coach.la \
	$(top_builddir)/rcsc/common/librcsc_common.la \
	$(top_builddir)/rcsc/net/librcsc_net.la \
	$(top_builddir)/rcsc/rcg/librcsc_rcg.la \
	$(top_builddir)/rcsc/param/librcsc_param.la \
	$(top_builddir)/rcsc/time/librcsc_time.la \
	$(top_builddir)/rcsc/geom/librcsc_geom.la \
	$(top_builddir)/rcsc/util/librcsc_util.la \
	$(CPPUNIT_LIBS)

# the players owned by rcsc::CoachWorldState (docs/plan/2026-12-21-00_maintenance.md 4.3).
# librcsc.la is built after this directory. Link the convenience libraries used by CoachWorldState.
run_test_coach_world_state_SOURCES = test_coach_world_state.cpp
run_test_coach_world_state_CXXFLAGS = $(CPPUNIT_CFLAGS) -Wall -W
run_test_coach_world_state_LDADD = \
	librcsc_coach.la \
	$(top_builddir)/rcsc/common/librcsc_common.la \
	$(top_builddir)/rcsc/rcg/librcsc_rcg.la \
	$(top_builddir)/rcsc/param/librcsc_param.la \
	$(top_builddir)/rcsc/time/librcsc_time.la \
	$(top_builddir)/rcsc/geom/librcsc_geom.la \
	$(top_builddir)/rcsc/util/librcsc_util.la \
	$(CPPUNIT_LIBS)

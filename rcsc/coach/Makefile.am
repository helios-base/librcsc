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
	run_test_coach_visual_sensor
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

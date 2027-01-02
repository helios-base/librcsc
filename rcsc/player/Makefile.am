## Process this file with automake to produce Makefile.in

noinst_LTLIBRARIES = librcsc_player.la

librcsc_player_la_SOURCES = \
	abstract_player_object.cpp \
	action_effector.cpp \
	audio_sensor.cpp \
	ball_object.cpp \
	body_sensor.cpp \
	debug_client.cpp \
	fullstate_sensor.cpp \
	intercept_simulator_player.cpp \
	intercept_simulator_self_v17.cpp \
	intercept_table.cpp \
	localization_default.cpp \
	object_table.cpp \
	penalty_kick_state.cpp \
	player_command.cpp \
	player_agent.cpp \
	player_config.cpp \
	player_matcher.cpp \
	player_matcher_default.cpp \
	player_object.cpp \
	player_state.cpp \
	say_message_builder.cpp \
	see_state.cpp \
	self_object.cpp \
	soccer_action.cpp \
	view_grid_map.cpp \
	view_mode.cpp \
	visual_sensor.cpp \
	world_model.cpp \
	world_state.cpp

librcsc_playerincludedir = $(includedir)/rcsc/player

librcsc_playerinclude_HEADERS = \
	abstract_player_object.h \
	action_effector.h \
	audio_sensor.h \
	ball_object.h \
	body_sensor.h \
	debug_client.h \
	free_message.h \
	fullstate_sensor.h \
	intercept.h \
	intercept_simulator_player.h \
	intercept_simulator_self.h \
	intercept_simulator_self_v17.h \
	intercept_table.h \
	localization.h \
	localization_default.h \
	object_table.h \
	penalty_kick_state.h \
	player_command.h \
	player_agent.h \
	player_config.h \
	player_matcher.h \
	player_matcher_default.h \
	player_object.h \
	player_predicate.h \
	player_state.h \
	say_message_builder.h \
	see_state.h \
	self_object.h \
	soccer_action.h \
	soccer_intention.h \
	view_area.h \
	view_grid_map.h \
	view_mode.h \
	visual_sensor.h \
	world_model.h \
	world_state.h

# used only by the unit tests (not installed)
noinst_HEADERS = \
	detail/test_player_scene.h

AM_CPPFLAGS = -I$(top_srcdir)
AM_CFLAGS = -Wall -W
AM_CXXFLAGS = -Wall -W
AM_LDFLAGS =

CLEANFILES = *~

if UNIT_TEST
TESTS = \
	run_test_player_predicate \
	run_test_debug_client \
	run_test_player_agent \
	run_test_world_model_players \
	run_test_player_matcher
endif

check_PROGRAMS = $(TESTS)

# the shapes and the heatmaps written by rcsc::DebugClient (a UDP socket on 127.0.0.1 acts as the debug server).
# librcsc.la is built after this directory. Link the convenience libraries used by PlayerAgent.
run_test_debug_client_SOURCES = test_debug_client.cpp
run_test_debug_client_CXXFLAGS = $(CPPUNIT_CFLAGS) -Wall -W
run_test_debug_client_LDADD = \
	librcsc_player.la \
	$(top_builddir)/rcsc/formation/librcsc_formation.la \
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

# the actions, the intention, the say messages and the parsers owned by
# rcsc::PlayerAgent, and the deprecated forms taking a raw pointer.
# librcsc.la is built after this directory. Link the convenience libraries used by PlayerAgent.
run_test_player_agent_SOURCES = test_player_agent.cpp
run_test_player_agent_CXXFLAGS = $(CPPUNIT_CFLAGS) -Wall -W
run_test_player_agent_LDADD = \
	librcsc_player.la \
	$(top_builddir)/rcsc/formation/librcsc_formation.la \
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

# the player predicates and evaluators given by reference, and the deprecated
# forms taking a raw pointer (docs/plan/2026-12-21-00_maintenance.md 4.3).
# librcsc.la is built after this directory. Link the convenience libraries used by WorldModel.
run_test_player_predicate_SOURCES = test_player_predicate.cpp
run_test_player_predicate_CXXFLAGS = $(CPPUNIT_CFLAGS) -Wall -W
run_test_player_predicate_LDADD = \
	librcsc_player.la \
	$(top_builddir)/rcsc/formation/librcsc_formation.la \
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

# the pairs of the seen players and the remembered players decided by rcsc::PlayerMatcherDefault
# (docs/plan/2027-01-01-00_player-matcher.md 4.3).
# librcsc.la is built after this directory. Link the convenience libraries used by WorldModel.
run_test_player_matcher_SOURCES = test_player_matcher.cpp
run_test_player_matcher_CXXFLAGS = $(CPPUNIT_CFLAGS) -Wall -W
run_test_player_matcher_LDADD = \
	librcsc_player.la \
	$(top_builddir)/rcsc/formation/librcsc_formation.la \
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

# the players that rcsc::WorldModel has after the see, hear and fullstate messages
# (docs/plan/2027-01-01-00_player-matcher.md 4.1).
# librcsc.la is built after this directory. Link the convenience libraries used by PlayerAgent.
run_test_world_model_players_SOURCES = test_world_model_players.cpp
run_test_world_model_players_CXXFLAGS = $(CPPUNIT_CFLAGS) -Wall -W
run_test_world_model_players_LDADD = \
	librcsc_player.la \
	$(top_builddir)/rcsc/formation/librcsc_formation.la \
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

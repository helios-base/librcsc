
add_library(rcsc_player OBJECT
  abstract_player_object.cpp
  action_effector.cpp
  audio_sensor.cpp
  ball_object.cpp
  body_sensor.cpp
  debug_client.cpp
  fullstate_sensor.cpp
  intercept_simulator_player.cpp
  intercept_simulator_self_v17.cpp
  intercept_table.cpp
  localization_default.cpp
  object_table.cpp
  penalty_kick_state.cpp
  player_command.cpp
  player_agent.cpp
  player_config.cpp
  player_matcher.cpp
  player_matcher_default.cpp
  player_object.cpp
  player_state.cpp
  say_message_builder.cpp
  see_state.cpp
  self_object.cpp
  soccer_action.cpp
  view_grid_map.cpp
  view_mode.cpp
  visual_sensor.cpp
  world_model.cpp
  world_state.cpp
  )

target_link_libraries(rcsc_player PRIVATE rcsc_build_settings)

install(FILES
  abstract_player_object.h
  action_effector.h
  audio_sensor.h
  ball_object.h
  body_sensor.h
  debug_client.h
  free_message.h
  fullstate_sensor.h
  intercept.h
  intercept_simulator_player.h
  intercept_simulator_self.h
  intercept_simulator_self_v17.h
  intercept_table.h
  localization.h
  localization_default.h
  object_table.h
  penalty_kick_state.h
  player_command.h
  player_agent.h
  player_config.h
  player_matcher.h
  player_matcher_default.h
  player_object.h
  player_predicate.h
  player_state.h
  say_message_builder.h
  see_state.h
  self_object.h
  soccer_action.h
  soccer_intention.h
  view_area.h
  view_grid_map.h
  view_mode.h
  visual_sensor.h
  world_model.h
  world_state.h
  DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/rcsc/player
  )

# unit tests (CppUnit): the same program as "make check" of the Autotools build
if(LIBRCSC_UNIT_TESTS)
  # the player predicates and evaluators given by reference, and the deprecated
  # forms taking a raw pointer (docs/plan/2026-12-21-00_maintenance.md 4.3)
  add_executable(run_test_player_predicate test_player_predicate.cpp)
  target_link_libraries(run_test_player_predicate PRIVATE rcsc_build_settings rcsc PkgConfig::CPPUNIT)
  add_test(NAME run_test_player_predicate COMMAND run_test_player_predicate)
  librcsc_set_unit_test_environment(run_test_player_predicate)

  # the shapes and the heatmaps written by rcsc::DebugClient (a UDP socket on 127.0.0.1 acts as the debug server)
  add_executable(run_test_debug_client test_debug_client.cpp)
  target_link_libraries(run_test_debug_client PRIVATE rcsc_build_settings rcsc PkgConfig::CPPUNIT)
  add_test(NAME run_test_debug_client COMMAND run_test_debug_client)
  librcsc_set_unit_test_environment(run_test_debug_client)

  # the actions, the intention, the say messages and the parsers owned by
  # rcsc::PlayerAgent, and the deprecated forms taking a raw pointer
  add_executable(run_test_player_agent test_player_agent.cpp)
  target_link_libraries(run_test_player_agent PRIVATE rcsc_build_settings rcsc PkgConfig::CPPUNIT)
  add_test(NAME run_test_player_agent COMMAND run_test_player_agent)
  librcsc_set_unit_test_environment(run_test_player_agent)

  # the players that rcsc::WorldModel has after the see, hear and fullstate messages
  # (docs/plan/2027-01-01-00_player-matcher.md 4.1)
  add_executable(run_test_world_model_players test_world_model_players.cpp)
  target_link_libraries(run_test_world_model_players PRIVATE rcsc_build_settings rcsc PkgConfig::CPPUNIT)
  add_test(NAME run_test_world_model_players COMMAND run_test_world_model_players)
  librcsc_set_unit_test_environment(run_test_world_model_players)
  set_tests_properties(run_test_world_model_players PROPERTIES TIMEOUT 180)

  # the pairs of the seen players and the remembered players decided by rcsc::PlayerMatcherDefault
  # (docs/plan/2027-01-01-00_player-matcher.md 4.3)
  add_executable(run_test_player_matcher test_player_matcher.cpp)
  target_link_libraries(run_test_player_matcher PRIVATE rcsc_build_settings rcsc PkgConfig::CPPUNIT)
  add_test(NAME run_test_player_matcher COMMAND run_test_player_matcher)
  librcsc_set_unit_test_environment(run_test_player_matcher)
  set_tests_properties(run_test_player_matcher PROPERTIES TIMEOUT 180)
endif()

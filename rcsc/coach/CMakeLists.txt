
add_library(rcsc_coach OBJECT
  coach_agent.cpp
  coach_audio_sensor.cpp
  coach_ball_object.cpp
  coach_command.cpp
  coach_config.cpp
  coach_debug_client.cpp
  coach_intercept_predictor.cpp
  coach_player_object.cpp
  coach_visual_sensor.cpp
  coach_world_model.cpp
  coach_world_state.cpp
  player_type_analyzer.cpp
  )

target_link_libraries(rcsc_coach PRIVATE rcsc_build_settings)

install(FILES
  coach_agent.h
  coach_audio_sensor.h
  coach_ball_object.h
  coach_command.h
  coach_config.h
  coach_debug_client.h
  coach_intercept_predictor.h
  coach_player_object.h
  coach_visual_sensor.h
  coach_world_model.h
  coach_world_state.h
  player_type_analyzer.h
  DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/rcsc/coach
  )

# unit tests (CppUnit): the same program as "make check" of the Autotools build
if(LIBRCSC_UNIT_TESTS)
  # the visual messages read by rcsc::CoachVisualSensor
  add_executable(run_test_coach_visual_sensor test_coach_visual_sensor.cpp)
  target_link_libraries(run_test_coach_visual_sensor PRIVATE rcsc_build_settings rcsc PkgConfig::CPPUNIT)
  add_test(NAME run_test_coach_visual_sensor COMMAND run_test_coach_visual_sensor)
  librcsc_set_unit_test_environment(run_test_coach_visual_sensor)

  # the decision timing of rcsc::CoachAgent before the reply to the init command,
  # and the option --transport (a UDP or TCP socket on 127.0.0.1 acts as the server)
  add_executable(run_test_coach_agent test_coach_agent.cpp)
  target_link_libraries(run_test_coach_agent PRIVATE rcsc_build_settings rcsc PkgConfig::CPPUNIT)
  add_test(NAME run_test_coach_agent COMMAND run_test_coach_agent)
  librcsc_set_unit_test_environment(run_test_coach_agent)
  set_tests_properties(run_test_coach_agent PROPERTIES TIMEOUT 180)

  # the players owned by rcsc::CoachWorldState (docs/plan/2026-12-21-00_maintenance.md 4.3)
  add_executable(run_test_coach_world_state test_coach_world_state.cpp)
  target_link_libraries(run_test_coach_world_state PRIVATE rcsc_build_settings rcsc PkgConfig::CPPUNIT)
  add_test(NAME run_test_coach_world_state COMMAND run_test_coach_world_state)
  librcsc_set_unit_test_environment(run_test_coach_world_state)

  # the shapes written by rcsc::CoachDebugClient
  # (a UDP socket on 127.0.0.1 acts as the debug server)
  add_executable(run_test_coach_debug_client test_coach_debug_client.cpp)
  target_link_libraries(run_test_coach_debug_client PRIVATE rcsc_build_settings rcsc PkgConfig::CPPUNIT)
  add_test(NAME run_test_coach_debug_client COMMAND run_test_coach_debug_client)
  librcsc_set_unit_test_environment(run_test_coach_debug_client)
endif()

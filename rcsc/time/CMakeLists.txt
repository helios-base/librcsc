
add_library(rcsc_time OBJECT
  timer.cpp
  )

target_link_libraries(rcsc_time PRIVATE rcsc_build_settings)

install(FILES
  time_stamp.h
  timer.h
  DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/rcsc/time
  )

# unit tests (CppUnit): the same program as "make check" of the Autotools build
if(LIBRCSC_UNIT_TESTS)
  # the comparison operators of rcsc::GameTime (rcsc/game_time.h, header only)
  add_executable(run_test_game_time test_game_time.cpp)
  target_link_libraries(run_test_game_time PRIVATE rcsc_build_settings rcsc PkgConfig::CPPUNIT)
  add_test(NAME run_test_game_time COMMAND run_test_game_time)
  librcsc_set_unit_test_environment(run_test_game_time)
endif()


add_library(rcsc_param OBJECT
  cmd_line_parser.cpp
  conf_file_parser.cpp
  ini_parser.cpp
  param_map.cpp
  rcss_param_parser.cpp
  )

target_link_libraries(rcsc_param PRIVATE
  rcsc_build_settings
  Boost::headers # header-only
  )

install(FILES
  cmd_line_parser.h
  conf_file_parser.h
  ini_parser.h
  param_map.h
  param_parser.h
  rcss_param_parser.h
  DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/rcsc/param
  )

# unit tests (CppUnit): the same program as "make check" of the Autotools build
if(LIBRCSC_UNIT_TESTS)
  # the options of rcsc::ParamMap, e.g. the same option given more than once
  # (docs/plan/2026-12-21-00_maintenance.md 4.4)
  add_executable(run_test_param_map test_param_map.cpp)
  target_link_libraries(run_test_param_map PRIVATE rcsc_build_settings rcsc PkgConfig::CPPUNIT)
  add_test(NAME run_test_param_map COMMAND run_test_param_map)
  librcsc_set_unit_test_environment(run_test_param_map)
endif()

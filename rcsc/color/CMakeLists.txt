
add_library(rcsc_color OBJECT
  rgb_color.cpp
  gradation_color_provider.cpp
  gray_scale_provider.cpp
  thermo_color_provider.cpp
  )

target_link_libraries(rcsc_color PRIVATE rcsc_build_settings)

install(FILES
  rgb_color.h
  gradation_color_provider.h
  gray_scale_provider.h
  thermo_color_provider.h
  DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/rcsc/color
  )

# a program that prints the thermo colors in PostScript (built with the
# tests as in the Autotools build, but not run as a test)
if(BUILD_TESTING)
  add_executable(thermo_color_test thermo_color_test.cpp)
  target_link_libraries(thermo_color_test PRIVATE rcsc_build_settings rcsc)
endif()

# unit tests (CppUnit): the same program as "make check" of the Autotools build.
# The sources are compiled into the test with _GLIBCXX_ASSERTIONS (not linked
# with librcsc), so that reading out of the colors stops the test.
# (docs/plan/2026-12-28-00_maintenance.md S6)
if(LIBRCSC_UNIT_TESTS)
  add_executable(run_test_color_provider
    test_color_provider.cpp
    rgb_color.cpp
    gradation_color_provider.cpp
    gray_scale_provider.cpp
    thermo_color_provider.cpp
    )
  target_compile_definitions(run_test_color_provider PRIVATE _GLIBCXX_ASSERTIONS)
  target_link_libraries(run_test_color_provider PRIVATE rcsc_build_settings PkgConfig::CPPUNIT)
  add_test(NAME run_test_color_provider COMMAND run_test_color_provider)
endif()

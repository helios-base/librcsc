# example programs (not installed). Built with -DLIBRCSC_BUILD_EXAMPLES=ON.
# (docs/plan/2026-12-21-00_maintenance.md 4.5, S13)

add_executable(test_result_writer
  result_writer.cpp
  result_writer_main.cpp
  )
target_link_libraries(test_result_writer PRIVATE
  rcsc_build_settings
  rcsc
  )

add_executable(test_loader
  loader_main.cpp
  )
target_link_libraries(test_loader PRIVATE
  rcsc_build_settings
  rcsc
  )

add_executable(test_gzifstream
  gzifstream_main.cpp
  )
target_link_libraries(test_gzifstream PRIVATE
  rcsc_build_settings
  rcsc
  )

add_executable(test_gzofstream
  gzofstream_main.cpp
  )
target_link_libraries(test_gzofstream PRIVATE
  rcsc_build_settings
  rcsc
  )

add_executable(test_param
  param_main.cpp
  )
target_link_libraries(test_param PRIVATE
  rcsc_build_settings
  rcsc
  )

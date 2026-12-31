
add_library(rcsc_common OBJECT
  abstract_client.cpp
  audio_codec.cpp
  audio_memory.cpp
  client_transport.cpp
  client_transport_asio.cpp
  client_transport_posix.cpp
  heatmap.cpp
  logger.cpp
  message_splitter.cpp
  offline_client.cpp
  online_client.cpp
  player_param.cpp
  player_type.cpp
  say_message_parser.cpp
  server_param.cpp
  soccer_agent.cpp
  stamina_model.cpp
  tcp_message_stream.cpp
  team_graphic.cpp
  )

# Boost.Asio is used only in client_transport_asio.cpp (the public headers do
# not include Boost)
target_link_libraries(rcsc_common PRIVATE
  rcsc_build_settings
  Boost::headers # header-only
  Threads::Threads
  )
# Boost.Asio is compiled with the hidden visibility, so that librcsc.so does
# not export its symbols, as the bundled simdjson (rcsc/rcg/CMakeLists.txt).
# client_transport_asio.cpp also defines BOOST_ASIO_DISABLE_VISIBILITY.
# (docs/plan/2026-12-30-00_net-asio.md D12, S22)
set_source_files_properties(client_transport_asio.cpp PROPERTIES
  COMPILE_OPTIONS "$<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-fvisibility=hidden;-fvisibility-inlines-hidden>"
  )
# zlib is used only in heatmap.cpp (the public headers do not include zlib.h)
if(ZLIB_FOUND)
  target_link_libraries(rcsc_common PRIVATE ZLIB::ZLIB)
endif()

install(FILES
  abstract_client.h
  audio_codec.h
  audio_memory.h
  audio_message.h
  free_message_parser.h
  freeform_message.h
  freeform_message_parser.h
  heatmap.h
  logger.h
  offline_client.h
  online_client.h
  player_param.h
  player_type.h
  say_message.h
  say_message_parser.h
  server_param.h
  soccer_agent.h
  stamina_model.h
  team_graphic.h
  DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/rcsc/common
  )

# unit tests (CppUnit): the same program as "make check" of the Autotools build
if(LIBRCSC_UNIT_TESTS)
  add_executable(run_test_server_param test_server_param.cpp)
  target_link_libraries(run_test_server_param PRIVATE rcsc_build_settings rcsc PkgConfig::CPPUNIT)
  add_test(NAME run_test_server_param COMMAND run_test_server_param)
  librcsc_set_unit_test_environment(run_test_server_param)

  add_executable(run_test_heatmap test_heatmap.cpp)
  target_link_libraries(run_test_heatmap PRIVATE rcsc_build_settings rcsc PkgConfig::CPPUNIT)
  add_test(NAME run_test_heatmap COMMAND run_test_heatmap)
  librcsc_set_unit_test_environment(run_test_heatmap)

  # the heatmaps written by rcsc::Logger
  add_executable(run_test_logger test_logger.cpp)
  target_link_libraries(run_test_logger PRIVATE rcsc_build_settings rcsc PkgConfig::CPPUNIT)
  add_test(NAME run_test_logger COMMAND run_test_logger)
  librcsc_set_unit_test_environment(run_test_logger)

  # rcsc::OnlineClient: the destination of the messages, and the loop of run()
  # (UDP sockets on 127.0.0.1). A test uses a thread to send during the wait.
  # The tests of the network have a time limit, in addition to the watchdog
  # (alarm) in the test programs. (docs/plan/2026-12-30-00_net-asio.md 4.1, S20)
  add_executable(run_test_online_client test_online_client.cpp)
  target_link_libraries(run_test_online_client PRIVATE rcsc_build_settings rcsc PkgConfig::CPPUNIT Threads::Threads)
  add_test(NAME run_test_online_client COMMAND run_test_online_client)
  librcsc_set_unit_test_environment(run_test_online_client)
  set_tests_properties(run_test_online_client PROPERTIES TIMEOUT 180)

  # rcsc::OnlineClient::run() interrupted by a signal, in child processes
  # (without CppUnit)
  add_executable(run_test_online_client_signal test_online_client_signal.cpp)
  target_link_libraries(run_test_online_client_signal PRIVATE rcsc_build_settings rcsc)
  add_test(NAME run_test_online_client_signal COMMAND run_test_online_client_signal)
  librcsc_set_unit_test_environment(run_test_online_client_signal)
  set_tests_properties(run_test_online_client_signal PROPERTIES TIMEOUT 180)

  # rcsc::MessageSplitter: the messages of TCP, split at the null characters
  add_executable(run_test_message_splitter test_message_splitter.cpp)
  target_link_libraries(run_test_message_splitter PRIVATE rcsc_build_settings rcsc PkgConfig::CPPUNIT)
  add_test(NAME run_test_message_splitter COMMAND run_test_message_splitter)
  librcsc_set_unit_test_environment(run_test_message_splitter)

  # rcsc::OnlineClient over TCP (TCP sockets on 127.0.0.1), with the POSIX and
  # the Boost.Asio implementations (docs/plan/2026-12-30-00_net-asio.md 4.4)
  add_executable(run_test_online_client_tcp test_online_client_tcp.cpp)
  target_link_libraries(run_test_online_client_tcp PRIVATE rcsc_build_settings rcsc PkgConfig::CPPUNIT Threads::Threads)
  add_test(NAME run_test_online_client_tcp COMMAND run_test_online_client_tcp)
  librcsc_set_unit_test_environment(run_test_online_client_tcp)
  set_tests_properties(run_test_online_client_tcp PROPERTIES TIMEOUT 300)
endif()

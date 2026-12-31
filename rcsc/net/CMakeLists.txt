
add_library(rcsc_net OBJECT
  host_address.cpp
  message_splitter.cpp
  poll_wait.cpp
  socket_util.cpp
  tcp_connection.cpp
  tcp_socket.cpp
  udp_socket.cpp
  )

target_link_libraries(rcsc_net PRIVATE rcsc_build_settings)

install(FILES
  host_address.h
  tcp_socket.h
  udp_socket.h
  DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/rcsc/net
  )

# unit tests (CppUnit): the same program as "make check" of the Autotools build
if(LIBRCSC_UNIT_TESTS)
  # rcsc::MessageSplitter: the messages of TCP, split at the null characters
  add_executable(run_test_message_splitter test_message_splitter.cpp)
  target_link_libraries(run_test_message_splitter PRIVATE rcsc_build_settings rcsc PkgConfig::CPPUNIT)
  add_test(NAME run_test_message_splitter COMMAND run_test_message_splitter)
  librcsc_set_unit_test_environment(run_test_message_splitter)
endif()

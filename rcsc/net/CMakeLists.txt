
add_library(rcsc_net OBJECT
  host_address.cpp
  poll_wait.cpp
  socket_util.cpp
  udp_socket.cpp
  )

target_link_libraries(rcsc_net PRIVATE rcsc_build_settings)

install(FILES
  host_address.h
  udp_socket.h
  DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/rcsc/net
  )

// -*-c++-*-

/*!
  \file udp_socket.h
  \brief UDP connection socket class Header File.
*/

/*
 *Copyright:

 Copyright (C) Hidehisa AKIYAMA, Hiroki SHIMORA

 This code is free software; you can redistribute it and/or
 modify it under the terms of the GNU Lesser General Public
 License as published by the Free Software Foundation; either
 version 3 of the License, or (at your option) any later version.

 This library is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 Lesser General Public License for more details.

 You should have received a copy of the GNU Lesser General Public
 License along with this library; if not, write to the Free Software
 Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA

 *EndCopyright:
 */

/////////////////////////////////////////////////////////////////////

#ifndef RCSC_NET_UDP_SOCKET_H
#define RCSC_NET_UDP_SOCKET_H

#include <rcsc/net/host_address.h>

#include <csignal>
#include <cstddef>
#include <string>

namespace rcsc {

/*!
  \class UDPSocket
  \brief UDP/IP connection socket class

  The socket is closed on exec, and non-blocking. If the constructor fails, it
  prints the reason to the standard error, and the socket is closed (isOpen()
  returns false). Only the lower 16 bits of a port number are used.
  (docs/plan/2026-12-31-00_tcp-posix.md 4.2, S15)
*/
class UDPSocket final {
private:

    //! socket file descriptor. -1 if the socket is closed. A signal handler may read it.
    volatile std::sig_atomic_t M_fd;

    //! local address
    HostAddress M_local_address;
    //! destination address
    HostAddress M_peer_address;

    // nocopyable
    UDPSocket( const UDPSocket & ) = delete;
    UDPSocket & operator=( const UDPSocket & ) = delete;

public:
    /*!
      \brief constructor for server socket
      \param port port number to receive packet.
    */
    explicit
    UDPSocket( const int port );

    /*!
      \brief constructor for client socket
      \param hostname remote host name (or IP address)
      \param port port number to send packet
     */
    UDPSocket( const char * hostname,
               const int port );

    /*!
      \brief destructor. close socket automatically
     */
    ~UDPSocket();

private:

    /*!
      \brief open the socket, and bind it to a local port
      \param port port number
      \return true if successful. false on failure, with the closed socket
    */
    bool open( const HostAddress::PortNumber port );

public:

    /*!
      \brief returns socket file descriptor
      \return socket file descriptor
    */
    int fd() const
      {
          return M_fd;
      }

    /*!
      \brief check if socket is opened or not.
      \return true if socket has the valid file descripter.
    */
    bool isOpen() const
      {
          return M_fd != -1;
      }

    /*!
      \brief close socket
      \return value that close(fd) returns if socket is opened, otherwise 0.
    */
    int close();

    /*!
      \brief get the local address object
      \return address object
     */
    const HostAddress & localAddress() const
      {
          return M_local_address;
      }

    /*!
      \brief get the port number of local address
      \return port number
     */
    HostAddress::PortNumber localPort() const
      {
          return M_local_address.portNumber();
      }

    /*!
      \brief get the peer address object
      \return address object
     */
    const HostAddress & peerAddress() const
      {
          return M_peer_address;
      }

    /*!
      \brief get the host name of destination address
      \return host name string
     */
    std::string peerName() const
      {
          return M_peer_address.toHostName();
      }

    /*!
      \brief get the port number of destination address
      \return port number
     */
    HostAddress::PortNumber peerPort() const
      {
          return M_peer_address.portNumber();
      }

     /*!
      \brief send datagram packet to the connected host.
      \param data the pointer to the data to be sent.
      \param len the length of data.
      \return the length of sent data if successfuly sent, otherwise -1.
     */
    int writeDatagram( const char * data,
                       const size_t len );

     /*!
      \brief send datagram packet to the specified host.
      \param data the pointer to the data to be sent.
      \param len the length of data.
      \param dest the target host address
      \return the length of sent data if successfuly sent, otherwise -1.
     */
    int writeDatagram( const char * data,
                       const size_t len,
                       const HostAddress & dest );

    /*!
      \brief receive datagram packet from the connected remote host.
      \param buf buffer to receive data
      \param len maximum length of the buffer array
      \param from the source host address is set to this variable
      \retval 0 error occured and errno is EWOULDBLOCK
      \retval -1 error occured
      \return the length of received data.
     */
    int readDatagram( char * buf,
                      const size_t len,
                      HostAddress * from );

};

} // end namespace

#endif

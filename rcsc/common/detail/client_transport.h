// -*-c++-*-

/*!
  \file client_transport.h
  \brief the connection between a client and rcssserver (not installed)
*/

/*
 *Copyright:

 Copyright (C) Hidehisa AKIYAMA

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

#ifndef RCSC_COMMON_DETAIL_CLIENT_TRANSPORT_H
#define RCSC_COMMON_DETAIL_CLIENT_TRANSPORT_H

// This header file is not installed. The installed header files only declare
// the class, and hold it by std::shared_ptr. It shows neither Boost, nor the
// addresses, nor the file descriptors, so that the implementations can be
// replaced without changing the installed header files.
// (docs/plan/2026-12-30-00_net-asio.md 4.2, S3, S6)

#include <cstddef>
#include <memory>
#include <string>

namespace rcsc {

/*!
  \class ClientTransport
  \brief the connection between a client and rcssserver, by the messages

  An implementation is made by create(). The functions do not throw.
  The implementations do not refer to AbstractClient and OnlineClient.
*/
class ClientTransport {
private:

    // nocopyable
    ClientTransport( const ClientTransport & ) = delete;
    ClientTransport & operator=( const ClientTransport & ) = delete;

protected:

    ClientTransport() = default;

public:

    /*!
      \brief destructor. defined in client_transport.cpp
     */
    virtual
    ~ClientTransport();

    /*!
      \brief create the implementation of a transport
      \param transport the name of the transport: "udp" or "tcp" (lower case)
      \return the implementation, or a null pointer for an unknown name or an
      unknown value of the environment variable RCSC_NET_BACKEND

      The environment variable RCSC_NET_BACKEND is read in each call, and
      selects the implementation of "udp" and "tcp": "posix" (the POSIX API,
      client_transport_posix.cpp) or "asio" (Boost.Asio,
      client_transport_asio.cpp), case-insensitive. If it is not set or empty,
      the default implementation is used, the same for UDP and TCP.
      (docs/plan/2026-12-30-00_net-asio.md 4.3, 4.4, S8, D16, D18)
     */
    static
    std::shared_ptr< ClientTransport > create( const std::string & transport );

    /*!
      \brief get the name of the implementation: "posix-udp", "posix-tcp",
      "asio-udp" or "asio-tcp"
     */
    virtual
    const char * name() const = 0;

    /*!
      \brief open the connection to the server
      \param hostname the host name or the address of the server
      \param port the port number of the server
      \return true if the connection is opened
     */
    virtual
    bool open( const char * hostname,
               const int port ) = 0;

    /*!
      \brief check if the connection is opened.
      A TCP connection is not open after it is closed (e.g. by the server)
      and all the received messages are given by receive(). A UDP connection
      stays open after open() succeeds.
     */
    virtual
    bool isOpen() const = 0;

    /*!
      \brief wait for a message from the server
      \param msec the time limit in milliseconds
      \return 1: a message can be received, 0: timeout, -1: failure (TCP:
      also the end of the connection without a message to receive)
     */
    virtual
    int wait( const int msec ) = 0;

    /*!
      \brief send a message to the server
      \param data the data to be sent. TCP: it must end with one null character.
      \param len the length of the data
      \return len, or -1 on failure
     */
    virtual
    int send( const char * data,
              const std::size_t len ) = 0;

    /*!
      \brief receive a message from the server, without waiting
      \param msg the message is set to this variable, if received
      \return the length of the message (1 or more), 0 if there is nothing to
      read, or -1 on failure (TCP: also the end of the connection)

      The UDP implementations also return 0 for an empty datagram, which is
      read and discarded (msg is not changed). Other datagrams may still be
      waiting: they are read by the next calls, one in each call.
      The TCP implementations give a message without its null character, and
      discard empty messages.
     */
    virtual
    int receive( std::string & msg ) = 0;
};

/*!
  \brief create the implementation by the POSIX API. defined in
  client_transport_posix.cpp. Use ClientTransport::create(), which calls this
  function.
  \param transport the name of the transport: "udp" or "tcp"
  \return the implementation, or a null pointer for an unknown name
 */
std::shared_ptr< ClientTransport > create_posix_client_transport( const std::string & transport );

/*!
  \brief create the implementation by Boost.Asio. defined in
  client_transport_asio.cpp, the only file that uses Boost.Asio.
  Use ClientTransport::create(), which calls this function.
  \param transport the name of the transport: "udp" or "tcp"
  \return the implementation, or a null pointer for an unknown name
 */
std::shared_ptr< ClientTransport > create_asio_client_transport( const std::string & transport );

}

#endif

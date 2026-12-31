// -*-c++-*-

/*!
  \file online_client.h
  \brief standard soccer client class Header File.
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

#ifndef RCSC_COMMON_ONLINE_CLIENT_H
#define RCSC_COMMON_ONLINE_CLIENT_H

#include <rcsc/common/abstract_client.h>
#include <rcsc/net/host_address.h>

#include <chrono>
#include <fstream>
#include <memory>
#include <string>

namespace rcsc {

class TCPConnection;
class UDPSocket;

/*!
  \class OnlineClient
  \brief standard soccer clientt class.

  This class
   - supplies UDP or TCP connection interfece to the rcssserver.
   - bridges socket event to the agent.
   - supplies an automated gzip compressor/decompressor (not on TCP).

  UDP: the messages are sent to the initial port of the server (the port given to
  connectTo()) until a message arrives from another port, the port dedicated to
  this client. A message from the initial port does not change the destination.

  TCP: the messages are terminated by a null character on one connection. When
  the connection ends, the server is regarded as not alive, after all the
  received messages are given to the agent. (docs/network.md)
 */
class OnlineClient
    : public AbstractClient {
private:

    //! "udp" or "tcp" (lower case), or an unknown name given to the constructor
    std::string M_transport_name;

    //! udp connection. null on TCP, and before connectTo()
    std::shared_ptr< UDPSocket > M_udp_socket;

    //! udp only: the initial port of the server, given to connectTo()
    HostAddress M_udp_init_address;

    //! udp only: the destination of the messages
    HostAddress M_udp_server_address;

    //! tcp connection (the class is not installed). null on UDP, and before connectTo()
    std::shared_ptr< TCPConnection > M_tcp_connection;

    //! true after the notice that the compression is not used on TCP is printed
    bool M_compression_notified;

    //! output file for offline logging
    std::ofstream M_offline_out;

public:

    /*!
      \brief default constructor. UDP is used.
     */
    OnlineClient();

    /*!
      \brief construct with the transport
      \param transport "udp" or "tcp", case-insensitive. connectTo() fails for
      another name (see isSupportedTransport()).
     */
    explicit
    OnlineClient( const std::string & transport );

    /*!
      \brief check if the transport is supported
      \param name the name of the transport
      \return true for "udp" and "tcp", case-insensitive
     */
    static
    bool isSupportedTransport( const std::string & name );

    /*!
      \brief destructor.
     */
    ~OnlineClient();

    /*!
      \brief program mainloop
      \param agent pointer to the soccer agent instance.

      Thie method keep infinite loop while client can estimate server is alive.
      To handle server message, poll() is used.
      Timeout interval of poll() is specified by M_interval_msec member variable.
      When server message is received, handleMessage() is called.
      When timeout occurs, handleTimeout() is called.
      When server is not alive, or poll() fails (e.g. interrupted by a signal),
      loop is end and handleExit() is called.
      On TCP, the server is not alive also when the connection has ended.
     */
    virtual
    void run( SoccerAgent * agent );

    /*!
      \brief connect to the soccer server by the transport given to the constructor.
      On TCP, this function waits for the server up to 5 seconds, in addition to
      the time to resolve the host name.
      \param hostname server host name
      \param port server port number
      \return true if connection is created.
     */
    virtual
    bool connectTo( const char * hostname,
                    const int port );

    /*!
      \brief send raw string to the server
      \param msg message to be sent
      \return the length of the sent data, -1 on failure, or 0 before connectTo()
     */
    virtual
    int sendMessage( const char * msg );


    /*!
      \brief receive server message in the socket queue.
      If an offline log file is opened, all received messages are recoreded to the file.
      \return length of received message, 0 if there is no message, or -1 on failure
     */
    virtual
    int receiveMessage();

    /*!
      \brief open the offline client log file.
      \param filepath file path string to be opened.
      \return result status.
     */
    virtual
    bool openOfflineLog( const std::string & filepath ) ;

    /*!
      \brief write "(think)" message to the offline log file.
     */
    virtual
    void printOfflineThink();

private:

    /*!
      \brief wait until a message can be received
      \param deadline the time limit
      \return 1 if a message can be received, 0 if the time limit passed, or -1
      if the wait failed, the TCP connection has ended, or there is no connection
     */
    int waitMessage( const std::chrono::steady_clock::time_point & deadline );

    /*!
      \brief connect to the soccer server by UDP
     */
    bool connectByUDP( const char * hostname,
                       const int port );

    /*!
      \brief connect to the soccer server by TCP
     */
    bool connectByTCP( const char * hostname,
                       const int port );

    /*!
      \brief called when the TCP connection returned -1. If the connection has
      ended, the server is regarded as not alive.
     */
    void checkConnection();

    /*!
      \brief set the compression level to 0 on TCP, because compressed data
      breaks the null-terminated messages
     */
    void disableCompression();
};

}

#endif

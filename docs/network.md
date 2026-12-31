# The connection to rcssserver

The agents of librcsc (the players, the online coaches and the trainers) connect to rcssserver by `rcsc::OnlineClient`.
This document describes how the connection is made, how to connect by TCP, and how to select the implementation of the connection.

## UDP and TCP

The agents connect to rcssserver by UDP by default.
The option `--transport` selects UDP or TCP:

| `--transport` | Connection |
|---|---|
| `udp` (the default) | UDP |
| `tcp` | TCP |

The value is case-insensitive.
An agent with any other value fails at its start (`init()` returns false, and the agent prints `Unsupported transport`).
The option can also be written in the configuration file of the agent, e.g. `transport : tcp` in `player.conf` and `coach.conf` of helios-base.
The port of the server is given by `--port` (`-p`), the same as UDP.

The TCP ports of rcssserver are disabled by default.
They are enabled by the following parameters of rcssserver (rcssserver 20, not released yet):

| Agent | Parameter of rcssserver | UDP port (default) |
|---|---|---|
| Players | `server::tcp_port` | `server::port` (6000) |
| Online coaches | `server::tcp_olcoach_port` | `server::olcoach_port` (6002) |
| Trainers (offline coaches) | `server::tcp_coach_port` | `server::coach_port` (6001) |

The value 0 disables the port, -1 uses the same number as the UDP port, and any other value is the number of the port.
For example, with the same numbers as UDP:

```
rcssserver server::tcp_port=-1 server::tcp_olcoach_port=-1 server::tcp_coach_port=-1
```

and `--transport tcp` (or `transport : tcp` in the configuration files) for the agents.
With the same numbers, the output of rcssserver does not show whether an agent connected by UDP or TCP.
To make sure that the agents connect by TCP, give the TCP ports other numbers (e.g. `server::tcp_port=7000`), and give the number to the agents by `--port`.

When the connection is refused, the agent prints the names of these parameters.

The start scripts of helios-base and helios do not pass unknown options to the agents.
The players and the online coaches can be connected by TCP with `transport : tcp` in their configuration files.
The trainers are started without a configuration file, so they need a change of the scripts, or to be started directly.

### The rules of TCP

rcssserver ends each message by one null character on TCP, in both directions.
librcsc follows these rules on TCP:

- A command is at most 8191 bytes before the null character.
  A longer command is not sent: the agent prints a line, and `sendMessage()` returns -1.
  (rcssserver closes the connection without a message when it receives a longer command.)
- rcssserver also takes a newline as the end of a command, so a command with a newline is split into two commands.
  The agent prints a notice the first time that it sends such a command, and sends the command without changing it.
  The commands made by librcsc do not contain newlines.
- The compression of the messages is not used.
  If the compression level is 1 or more, the agent prints a notice once and sets the level to 0.
  (rcssserver 20 does not support the compression on any connection.)
- A message from the server is given to the agent whole, also when it is longer than 8192 bytes.
  (On UDP, rcssserver sends a longer message as several datagrams.)
  A message longer than 1 MiB closes the connection.
- The connection waits for the server at most 5 seconds.
- A command that cannot be written at once (the send buffer of the socket is full) is dropped, and `sendMessage()` returns -1, the same as UDP.
  If only a part of a command is written, no more commands are sent, and the connection is closed after the messages that have arrived are read.
- Writing to a closed connection does not raise `SIGPIPE`.
- A command sent by a signal handler (e.g. `(bye)` of `finalize()`) in the middle of sending another command is not sent, so that the two commands are not mixed.
  rcssserver takes the end of the connection as `(bye)`.
  This assumes that the signal handler ends the program (e.g. by `std::exit()`, as the programs of helios-base do):
  the agent makes every command in one buffer, which the command of the signal handler overwrites,
  so the interrupted command would be broken if the signal handler returned (also on UDP).
  A signal handler should not receive messages (`receiveMessage()`).

rcssserver closes the connection without a message, e.g. when the game ends or the agent is disconnected.
The messages that arrived before the close are given to the agent first.
Then `OnlineClient` takes the server as stopped (`setServerAlive( false )`), and `run()` ends.
It prints a line

```
(OnlineClient) the connection to the server has ended.
```

unless the agent has already stopped by itself (e.g. after it sent `(bye)` at the end of a game).
The agent does not send `(bye)` after the connection has ended.

On TCP, the log of the commands of rcssserver (the `.rcl` file) may not contain the `(bye)` of some agents at the end of a game.
When rcssserver fails to send a message to an agent that has already closed its connection,
it closes the connection without reading the commands that have arrived, and the `(bye)` of the agent is lost.
rcssserver takes the end of the connection as `(bye)`, so the game is not affected.

## The implementations of the connection

librcsc has two implementations of the connections to rcssserver.
Both are always built into librcsc, and one of them is selected at run time.
Each implementation supports UDP and TCP.

| Name | Implementation | Note |
|---|---|---|
| `posix` | POSIX sockets (the classes of `rcsc/net` for UDP), waiting for the messages by `poll()` | the default |
| `asio` | Boost.Asio, waiting for the messages by `io_context` | Boost.Asio is used only in `rcsc/common/client_transport_asio.cpp` |

The environment variable `RCSC_NET_BACKEND` selects the implementation, for both UDP and TCP:

| `RCSC_NET_BACKEND` | UDP | TCP | Output |
|---|---|---|---|
| not set, or empty | the default (`posix-udp`) | the default (`posix-tcp`) | none |
| `posix` (case-insensitive) | `posix-udp` | `posix-tcp` | a line to the standard error, once in each process |
| `asio` (case-insensitive) | `asio-udp` | `asio-tcp` | a line to the standard error, once in each process |
| any other value | none: the connection fails (`connectTo()` returns false) | the same | an error |

For example, to run a team with the Boost.Asio implementation:

```
RCSC_NET_BACKEND=asio ./start.sh
```

Each agent prints a line like this when it connects:

```
rcsc: RCSC_NET_BACKEND=asio: the connections use the Boost.Asio implementation.
```

The variable is read every time an agent connects to the server, so the source code and the start scripts of the team do not need any change.
The notices described in this document (this line, the end of the connection, the compression and the newline) do not contain the words "error" or "unsupported", which some scripts take as a failure of a game.
The lines for a wrong setting (an unknown value of `--transport` or of `RCSC_NET_BACKEND`) are errors.
The debug clients (`rcsc::DebugClient` and `rcsc::CoachDebugClient`), which send to the debug server of soccerwindow2,
still use `rcsc/net`, and are not affected by the variable.

## Known differences between the implementations

The two implementations send and receive the same messages, and give the same results to the agents.
They differ in the following points.

| Point | `posix` | `asio` |
|---|---|---|
| A signal during the wait of `OnlineClient::run()`, whose handler returns | `poll()` fails (`poll: Interrupted system call`), and `run()` ends | the wait continues |
| A port number out of the range (0-65535) | UDP: truncated to 16 bits. TCP: `connectTo()` fails | `connectTo()` fails |
| The messages when the host name cannot be resolved, and when sending or receiving fails | the messages of `getaddrinfo()` and of the system calls | the messages of Boost.Asio |
| The file descriptors of a connection | 1 (the socket) | 4 (the socket, and the epoll, eventfd and timerfd descriptors of `io_context`). No thread is made |
| The CPU time of the agents | (the reference) | about 2% more than `posix` over UDP (measured in the synchronous mode with the agents of helios-base on one Linux machine; e.g. each wait makes one more system call) |

- A signal handler that ends the program in the handler (e.g. by `std::exit()`, as the agents of helios-base and helios) works with both implementations.
- Both implementations set close-on-exec to all their descriptors, and connect only by IPv4 (an IPv6 address, e.g. `::1`, fails).
- Both implementations wait for one descriptor by `poll()` or epoll, so the number of the descriptor has no limit (unlike `select()`, which cannot wait for a descriptor whose number is `FD_SETSIZE` (1024) or more).
- The `asio` implementation, and the TCP connections of both implementations, have been tested only on Linux.

The unit tests of the connection (`run_test_online_client`, `run_test_online_client_tcp`, `run_test_online_client_signal` and `run_test_coach_agent`)
run for both implementations, by setting `RCSC_NET_BACKEND` in the test programs (see [build.md](build.md#running-the-tests)).

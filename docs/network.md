# The connection to rcssserver

The agents of librcsc (the players, the online coaches and the trainers) connect to rcssserver by `rcsc::OnlineClient`.
This document describes how the connection is made, and how to select its implementation.

## The implementations of the UDP connection

librcsc has two implementations of the UDP connection to rcssserver.
Both are always built into librcsc, and one of them is selected at run time.

| Name | Implementation | Note |
|---|---|---|
| `legacy` | the classes of `rcsc/net` (POSIX sockets), waiting for the messages by `select()` | the implementation before Boost.Asio. The default |
| `asio` | Boost.Asio, waiting for the messages by `io_context` | Boost.Asio is used only in `rcsc/common/client_transport_asio.cpp` |

The environment variable `RCSC_NET_BACKEND` selects the implementation:

| `RCSC_NET_BACKEND` | Implementation | Output |
|---|---|---|
| not set, or empty | the default (`legacy`) | none |
| `legacy` (case-insensitive) | `legacy` | a line to the standard error, once in each process |
| `asio` (case-insensitive) | `asio` | a line to the standard error, once in each process |
| any other value | none: the connection fails (`connectTo()` returns false) | an error |

For example, to run a team with the Boost.Asio implementation:

```
RCSC_NET_BACKEND=asio ./start.sh
```

Each agent prints a line like this when it connects:

```
rcsc: RCSC_NET_BACKEND=asio: the UDP connections use the Boost.Asio implementation.
```

The variable is read every time an agent connects to the server, so the source code and the start scripts of the team do not need any change.
The line does not contain the words "error" or "unsupported", which some scripts take as a failure of a game.
The debug clients (`rcsc::DebugClient` and `rcsc::CoachDebugClient`), which send to the debug server of soccerwindow2,
still use `rcsc/net`, and are not affected by the variable.

## Known differences between the implementations

The two implementations send and receive the same messages, and give the same results to the agents.
They differ in the following points.

| Point | `legacy` | `asio` |
|---|---|---|
| A signal during the wait of `OnlineClient::run()`, whose handler returns | `select()` fails (`select: Interrupted system call`), and `run()` ends | the wait continues |
| A port number out of the range (0-65535) | truncated to 16 bits | `connectTo()` fails |
| The messages when the host name cannot be resolved, and when sending or receiving fails | the messages of `getaddrinfo()`, `sendto` and `recvfrom` | the messages of Boost.Asio |
| The file descriptors of a connection | 1 (the socket) | 4 (the socket, and the epoll, eventfd and timerfd descriptors of `io_context`). No thread is made |
| The descriptor numbers | a socket whose number is `FD_SETSIZE` (1024) or more does not fit in the descriptor set of `select()`: the agent aborts at its first wait (the check of glibc with `_FORTIFY_SOURCE`), or the behavior is undefined | no limit |
| The CPU time of the agents | (the reference) | about 2% more than `legacy` (measured in the synchronous mode with the agents of helios-base on one Linux machine; e.g. each wait makes one more system call) |

- A signal handler that ends the program in the handler (e.g. by `std::exit()`, as the agents of helios-base and helios) works with both implementations.
- Both implementations set close-on-exec to all their descriptors, and connect only by IPv4 (an IPv6 address, e.g. `::1`, fails).
- The `asio` implementation has been tested only on Linux.

The unit tests of the connection (`run_test_online_client`, `run_test_online_client_signal` and `run_test_coach_agent`)
run for both implementations, by setting `RCSC_NET_BACKEND` in the test programs (see [build.md](build.md#running-the-tests)).

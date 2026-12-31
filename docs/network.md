# The connection to rcssserver

The agents of librcsc (the players, the online coaches and the trainers) connect to rcssserver by `rcsc::OnlineClient`.
This document describes how to connect by TCP, and the rules of the connection.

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

When the server refuses the connection, the agent prints the names of these parameters.

The start scripts of helios-base and helios do not pass unknown options to the agents.
The players and the online coaches can be connected by TCP with `transport : tcp` in their configuration files.
The trainers are started without a configuration file, so they need a change of the scripts, or to be started directly.

## The rules of TCP

rcssserver ends each message by one null character on TCP, in both directions.
librcsc follows these rules on TCP:

- A command is at most 8191 bytes before the null character.
  A longer command is not sent: the agent prints a line, and `sendMessage()` returns -1.
  (rcssserver closes the connection without a message when it receives a longer command.)
- rcssserver also takes a newline as the end of a command, so a command with a newline is split into two commands.
  The agent prints a notice the first time that it sends such a command, and sends the command without changing it.
  The commands made by librcsc do not contain newlines.
- The compression of the messages is not used.
  If the server accepts the option `--compression` of the agent, the agent prints a notice once and does not compress the messages.
  (rcssserver 20 does not support the compression on any connection.
  It replies `(warning compression_unsupported)` to the option, and the agent prints this reply, also on UDP.)
- A message from the server is given to the agent whole, also when it is longer than 8192 bytes.
  (On UDP, rcssserver sends a longer message as several datagrams.)
  A message longer than 1 MiB closes the connection.
- The agent connects to the first IPv4 address of the host, and waits for the server at most 5 seconds.
- A command that cannot be written at once (the send buffer of the socket is full) is dropped, and `sendMessage()` returns -1, the same as UDP.
  If only a part of a command is written, no more commands are sent, and the connection is closed after the messages that have arrived are read.
- Writing to a closed connection does not raise `SIGPIPE`.
- A command sent by a signal handler (e.g. `(bye)` of `finalize()`) in the middle of sending another command is not sent, so that the two commands are not mixed.
  rcssserver takes the end of the connection as `(bye)`.
  This assumes that the signal handler ends the program (e.g. by `std::exit()`, as the programs of helios-base do):
  the agent makes every command in one buffer, which the command of the signal handler overwrites,
  so the interrupted command would be broken if the signal handler returned (also on UDP).
  A signal handler should not receive messages (`receiveMessage()`).

The notices that librcsc prints for the newline, the compression and the end of the connection (below)
do not contain the words "error" or "unsupported", which some scripts take as a failure of a game.

The TCP connection has been tested only on Linux.

## The end of the connection of TCP

rcssserver closes the connection without a message, e.g. when the game ends or the agent is disconnected.
The messages that arrived before the close are given to the agent first.
Then `OnlineClient` takes the server as stopped (`setServerAlive( false )`), and `run()` ends.
It prints a line

```
(OnlineClient) the connection to the server has ended.
```

unless the agent has already stopped by itself (e.g. after it sent `(bye)` at the end of a game).
The agent does not send `(bye)` after the connection has ended.

The log of the commands of rcssserver (the `.rcl` file) may not contain the `(bye)` of some agents at the end of a game, on UDP and TCP.
When rcssserver sends a message to an agent that has already ended after its `(bye)`, the message is refused,
and rcssserver closes the connection without reading the `(bye)` that has arrived.
rcssserver takes the end of the connection as `(bye)`, so the game is not affected.

## The wait for the messages

`OnlineClient::run()` waits for the messages by `poll()`, on UDP and TCP.
A signal during the wait makes `poll()` fail. When the signal handler returns, `run()` prints `poll: Interrupted system call` and ends.
A signal handler that ends the program in the handler (e.g. by `std::exit()`, as the agents of helios-base and helios) is also supported.

The debug clients (`rcsc::DebugClient` and `rcsc::CoachDebugClient`), which send to the debug server of soccerwindow2, always use UDP.

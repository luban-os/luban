# luban.ipc

How the programs of luban speak to each other: a question is a call on the bus, a verb with JSON and with handles beside it.

| In `src/` | What it holds |
|---|---|
| `client.cppm` | `Outside`: the luban a program asks, the manager of a home or, from a run, the luban outside of it |
| `service.cppm` | a service as a program: one of each for a home, until nothing asks for it |
| `protocol.cppm` | what the first program in an environment and the luban outside say, by name |
| `streams.cppm` | the streams of this program, lent to one that carries them on |
| `terminal.cppm` | a terminal for a run that goes on by itself, by `openhal-terminal` |
| `relay.cppm` | bytes between two connections, both ways |
| `wire.cppm` | the bus and streams over the one control port of a machine |

- Who asks is known by the way they came, never by what they say.
- It judges no question: `authority` does, where the question is answered.

`mcpp test -p ipc` runs its cases.

More: [the services](../../docs/91-architecture.md#the-services).

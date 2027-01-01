# luban.lending

The sound, the microphone, the screen, the keyboard and the pointer of one computer for a run at another of its owner's. Two programs stand
between the two and speak [openhal](https://github.com/openlifa/openhal) over a stream of bytes (its §3.13 to §3.17,
[openhal.far](https://github.com/luban-os/ohal)).

| | Where | In the place of |
|---|---|---|
| `borrow` | where the run is | the device's provider, for one program of the run |
| `lend` | where the device is | a user of the system's own provider; a screen is a window there |

It opens no way and judges nobody: whoever starts the two says what the stream is (`luban.ipc.relay`), and has asked before. Neither side is
believed by the other. Where the way ends, the device is unplugged for the program, and the provider is let go. The cases are
`apps/luban/tests/e2e/test_sharing.cpp`.

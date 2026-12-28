# luban.provision

An environment as a run is given it: its directories opened, its hosts reachable, its variables said. What `environment`
chose is made here.

| In `src/` | What it holds |
|---|---|
| `places.cppm` | the directories of a run, as handles with the names the run knows them by; its branches, asked of the service `versions` |
| `hosts.cppm` | a proxy at the loopback of the environment, for the hosts it names |
| `devices.cppm` | a name in the environment for a device it has: whoever connects there is given a provider |
| `proxy.cppm` | what a program asks of an HTTP proxy, as data |
| `variables.cppm` | what a program is told by its variables |
| `zone.cppm` | the zone of whoever is at this computer, as a rule a system without files of zones reads |
| `explained.cppm` | what would run and what decided each part of it, without running it |

- Names in a directory a run writes to are opened from the directory above them, never through a link.
- What holds a program to its environment is subos'.

`mcpp test -p provision` runs its cases.

More: [the architecture](../../docs/91-architecture.md).

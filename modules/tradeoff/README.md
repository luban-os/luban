# luban.tradeoff

A trade-off is a choice that has no better side and that nothing known here settles: a copy kept ready makes the next branch quick and takes
room on the disk. This module knows which there are, what each gives and costs, and what is chosen.

| | |
|---|---|
| `tradeoffs.toml` | those of luban itself. Each says what it is, `gives`, `costs`, which `values` it can have, how it is `normally`, and the same in Chinese |
| `build.mcpp` | gathers the files of all owners into the program, so that what is listed is what was built |
| `src/tradeoff.cppm` | `tradeoffs()`; `Chosen`, what is in force on a system; `choose` |

- Whoever owns a trade-off declares it beside its code and asks `Chosen` for its value. Nothing here knows what one means, so a new one of
  an owner that is here needs no change of luban.
- A choice is a word of `settings.toml`, by the name of the trade-off. `choices.json` has who chose it, and when.
- `luban.prefer` is a trade-off as the others, which the others may name: `under` says what one is where the system prefers speed, latency, memory or
  power and nobody chose it. Programs are told by `KAL_RESOURCES`.
- Nothing changes by itself. An agent asks its owner first (`tradeoff.set` in [may.toml](../../docs/11-agents.md#maytoml)).
- What has a better side is no trade-off and is simply so; nor is the boundary of a run one, or what luban promised to keep.

More: [the architecture](../../docs/91-architecture.md).

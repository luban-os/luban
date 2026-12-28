# AGENTS.md

`luban-os/luban` is Luban OS ([README.md](README.md)): four programs over the modules they share, and the place where
subsystems that do not know each other are joined. How it is put together:
[docs/91-architecture.md](docs/91-architecture.md).

## Layout

```
apps/      the programs, each by its name; the cases that run luban for real are apps/luban/tests/e2e
modules/   what they share: home runner run authority environment ipc secrets provision machine supervisor changes
tests/     e2e/ the checks of the installed package; nets/ systems with a network each, in scenes; ledgers/ the requirements
docs/      for who uses it, in English and in docs/zh/; 91 and those after it are for developers
tools/     lint.py with allowed.txt; ci/
```

## Rules

- **A name says what a thing is about**, one word for one thing. A module is `luban.<directory>.<file>`; the one that gives
  a directory its name is `luban.<directory>`. All of it is in the namespace `luban`.
- **A module depends only on those named before it** in the manifest at the root. What two programs need is a module; what
  one alone needs is that program's.
- **A subsystem is joined in one place** (`tools/allowed.txt`): mvm in `modules/machine`, agentsys in `apps/luban-agent`, xfs
  in `modules/provision` and the service `versions`, oanet and oferry in the service `nodes`, plugins in `luban.service.plugins`. Never openhal, ohal, xlings or a system.
- **No header, no preprocessor, no question which system this is**: what can be done is asked of openkal and mcpplibs.os.
- **A module is one `.cppm`**: its interface first, the rest after `module :private;`. It answers with data and with reasons;
  only the programs, and `supervisor` on the streams of its run, speak to a person.
- **What somebody outside wrote is content**: it is read by the service `nodes` alone, told as theirs (`outside`), and never put before
  an agent as if the system said it. Keys are the manager's, and what is signed was asked for here.
- **What a run wrote decides nothing outside of it**: a name in a directory runs write in is opened by handles, through no
  link, and git is started there with `kGit` alone.
- **Tests** are mcpplibs.mtest programs with `clause{"ID"}` over `tests/ledgers/`: unit tests beside their module, cases that
  start programs beside the program. A correction has a case that fails without it. They use homes of their own, and never a
  person's.
- **Documents** state what is so, in both languages. Each package has a README of at most 50 lines. Nothing identifies a person.
- Commits: `<type>(<scope>): <description>`; one pull request, green on Linux, macOS and Windows.

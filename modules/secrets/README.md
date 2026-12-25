# luban.secrets

Keys and passwords taken out of text before it goes where it was not, and put back when it returns. A mark stands in the
place of each, `<secret:KIND:xxxx>`: the same for the same secret, by a key of this machine.

```cpp
auto filtered = luban::hidden(text, key);                        // the text with marks, and what they stand for
auto original = luban::shown_again(filtered.text, filtered.found);
```

| In `src/` | What it holds |
|---|---|
| `secrets.cppm` | what is a secret, `hidden` and `shown_again`, and the key of this machine |
| `rules.cppm` | the rules, as TOML; `secrets.toml` of a person adds to them |
| `unsaid.cppm` | text as it may leave where it was written: into a record, to somebody else, into what is remembered |

- What the rules do not know they cannot hide.
- Files keep their secrets unless a run names them in `hide_secrets_in`; the service `versions` then gives its branch marks.

`mcpp test -p secrets` runs its cases.

More: [runs](../../docs/10-runs.md).

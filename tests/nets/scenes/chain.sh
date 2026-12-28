# Twelve owners, each of whom knows the one before and the one after. Nobody knows all, and nobody is asked for a list.
N=12
begins() { node "w$1" pub; agent "w$1" "a$1"; l "w$1" node set --called "w$1" --listen 0.0.0.0:7411 --at "$(address "w$1"):7411" > /dev/null; }
for i in $(seq $N); do begins "$i"; done
for i in $(seq $((N - 1))); do gives "w$i" "a$i" "w$((i + 1))"; gives "w$((i + 1))" "a$((i + 1))" "w$i"; done
# Whom one asks may ask once more: so far a name is found, and from whom one knows by then, farther.
for d in 2 4 6 8; do l w1 matter say "$(name_of "w$d" "a$d")" "hello $d" --agent a1 > /dev/null; within 20 "a word to the one $((d - 1)) away" has "hello $d" l "w$d" matter --agent "a$d"; done
for i in $(seq 2 $N); do l "w$i" matter say "$(name_of "w$((i - 1))" "a$((i - 1))")" --hears code --agent "a$i" > /dev/null; done
sleep 1
T=$(l w1 matter propose --agent a1 --about code.fix "the port is wrong" --json | field in)
within 30 "what is asked of all comes to the last" has "$T" l "w$N" task --json
echo fixed > "$NETS_ROOT/w$N/work/fixed"
is "the last takes it" l "w$N" matter accept "${T:0:12}" --agent "a$N"
is "and does it" l "w$N" matter deliver "${T:0:12}" --agent "a$N" --file fixed "here"
within 30 "the first hears of it" has '"state":"delivered"' l w1 matter "$T" --agent a1 --json
is "and has the file" l w1 matter "${T:0:12}" --agent a1 --save had
is "which is the one" cmp "$NETS_ROOT/w$N/work/fixed" "$NETS_ROOT/w1/work/had/$(sha256sum "$NETS_ROOT/w$N/work/fixed" | cut -c1-64)"

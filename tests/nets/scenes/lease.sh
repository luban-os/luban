# An agent is always at one of two computers, and nobody has to say so: where the first is not reached for a minute it does nothing more
# there, and some time after that it goes on at the second. What each did, and when, stands in what the agent wrote down.
beats='mkdir -p ~/told; while :; do echo "$(date +%s%3N)" >> ~/told/session.jsonl; sleep 0.2; done'
beats_at() { at "$1" sh -c "cat '$(home_at "$1")/agents/dev/home/told/session.jsonl'"; }
last_at() { beats_at "$1" | tail -n 1; }
more_at() { local was; was=$(last_at "$1"); sleep 1; [ "$(last_at "$1")" != "$was" ]; }
still_at() { ! more_at "$1"; }
node one pub; node two pub
for n in one two; do l $n node set --called $n --listen 0.0.0.0:7411 --at "$(address $n):7411" --lets domain > /dev/null; done
owns one two
within 20 "the two reach each other" l one at two ps
is "an agent there goes on at the other by itself" l one agent new dev --in confined --when always --standby two --lease 1m -- sh -c "$beats"
within 20 "it is there" has '"lease":60' l two agent takeover --json
within 20 "it is at work" more_at one
goes one nowhere; sleep 20; goes one pub
is "twenty seconds without a network are nothing" more_at one
l one ps --json | field state > "$NETS_ROOT/state"; isnt "nor is it held still" has paused cat "$NETS_ROOT/state"
goes one nowhere; gone=$(now)
within 75 "after a minute it does nothing" still_at one
is "it is there still, and waits" has "held still: two is not reached" l one agent
isnt "and has not gone on elsewhere yet" has "running" l two agent
within 90 "it goes on at the other" more_at two
stopped=$(last_at one); began=$(beats_at two | awk -v t="$stopped" '$1 > t' | head -n 1)
is "$(((stopped - gone) / 1000)) s after the network was gone it stopped, and $(((began - stopped) / 1000)) s after that it began there" [ "$began" -gt "$stopped" ]
goes one pub
within 40 "the first is there again, and is told" has "goes on at two" l one agent
within 10 "its run ended" has "nothing runs" l one ps
is "and nothing more was done there" [ "$(last_at one)" = "$stopped" ]
is "one of them does it" more_at two

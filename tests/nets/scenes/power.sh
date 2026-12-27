# A computer that has just been set up loses its power, again and again: what luban said was done is done, and it goes on.
printed() { at one sh -c 'cat "$1/keys/$(cat "$1/keys/node").card"' - "$(home_at one)"; }
node one pub
is "a run on a branch changes something" l one run --detach --branch -- sh -c 'echo changed > made; sleep 1000'
within 10 "it is seen" has "made" l one diff 1
off one; node one
within 30 "after the first cut its end is known" has "ended" l one ps --all
is "what it changed is there still" has "made" l one diff 1
is "and another one starts" l one run --branch -- true
is "with a number of its own" has '"run":2' l one show 2 --json
is "what was changed can be taken" l one take 1 --yes
is "and is in the project" at one cat made
for i in 1 2 3 4 5; do
    l one node set --called "one$i" > /dev/null; l one agent new "a$i" > /dev/null; l one node card > /dev/null; card=$(printed)
    off one; node one
    is "cut $i: a card that was given is the one there is" [ "$(printed)" = "$card" ]
    is "cut $i: an agent that was made is there, and has its name" l one agent keys "a$i"
done
is "a run starts still" l one run --in confined -- true

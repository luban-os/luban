# The other node of an agent with a lease is not to be reached, and the agent is held still. Its owner says that it goes on here: it does at
# once, and that node is told when it is reached again, so that it does not go on there as well.
none_at() { [ "$(l "$1" agent takeover --json | tr -d ' \n' | grep -c '^\[\]')" = 1 ]; }
node one pub; node two pub
for n in one two; do l $n node set --called $n --listen 0.0.0.0:7411 --at "$(address $n):7411" --lets domain > /dev/null; done
owns one two
within 20 "the two reach each other" l one at two ps
is "an agent there goes on at the other by itself" l one agent new dev --in confined --when always --standby two --lease 1m -- sh -c "$beats"
within 20 "it is there" has '"lease":60' l two agent takeover --json
within 20 "it is at work" more_at one
goes two nowhere
within 80 "a minute after the other was reached last it does nothing" still_at one
within 10 "and that is said" has "held still: two is not reached" l one agent
is "its owner says that it goes on here" l one agent takeover dev
within 10 "it is at work again, as it was" more_at one
is "and what the other has of it is said" has "two, which is told" l one show agent/dev
goes two pub
within 45 "the other is there again, and has nothing of it any more" none_at two
sleep 5
is "it goes on here" more_at one
isnt "and there" has "running" l two agent

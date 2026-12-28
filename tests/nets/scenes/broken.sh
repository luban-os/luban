# What a person wrote of an agent with a lease does not read any more: it is as it was between the two nodes, and the other one, which
# hears of it, does not go on with it. What luban wrote of the two does not read: it is held still until that does. And where the two do
# not reach each other it is held still here.
node one pub; node two pub
for n in one two; do l $n node set --called $n --listen 0.0.0.0:7411 --at "$(address $n):7411" --lets domain > /dev/null; done
owns one two
within 20 "the two reach each other" l one at two ps
is "an agent there goes on at the other by itself" l one agent new dev --in confined --when always --standby two --lease 1m -- sh -c "$beats"
within 20 "it is there" has '"lease":60' l two agent takeover --json
within 20 "it is at work" more_at one
at one sh -c "echo 'lease = \"30s\" and more' >> '$(home_at one)/agents/dev/agent.toml'"
isnt "its definition reads" l one agent set dev --purpose x
sleep 125    # the other goes on with it after two minutes without a word
isnt "it went on there" has "running" l two agent
is "it is at work here" more_at one
was="$(home_at one)/agents/dev/standby.json"
at one sh -c "cp '$was' '$was.whole'; echo '{' > '$was'"
within 10 "whether it went on elsewhere does not read, and it does nothing" still_at one
at one sh -c "mv '$was.whole' '$was'"
within 10 "that reads again, and it goes on" more_at one
goes one nowhere
within 80 "and does nothing where the other is not reached for a minute" still_at one

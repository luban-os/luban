# A computer is lost, and another of the same person's goes on with its agent when they say so. One the agent has to do with, whose own
# computer had no power meanwhile, goes on with the same agent; and the computer that was lost is told when it comes back.
beats='mkdir -p ~/told; while :; do echo "{\"at\": \"$(date +%s%3N)\"}" >> ~/told/session.jsonl; sleep 0.2; done'
beats_at() { at "$1" sh -c "cat '$(home_at "$1")'/agents/dev/home/told/session.jsonl" | wc -l; }
more_at() { local was; was=$(beats_at "$1"); sleep 1; [ "$(beats_at "$1")" -gt "$was" ]; }
still_at() { ! more_at "$1"; }
node hub pub; node one home; node two office; node eve abroad
l hub node set --called hub --listen 0.0.0.0:7411 --at "$(address hub):7411" > /dev/null
for n in one two; do l $n node set --called $n --lets domain > /dev/null; done
owns one hub; owns one two
gives hub - eve; l eve node set --called eve > /dev/null; gives eve - hub; agent eve ops
within 20 "the two reach each other" l one at two ps
is "an agent there has another for its standby" l one agent new dev --purpose "keeps count" --in confined --when always --standby two -- sh -c "$beats"
gives one dev eve; gives eve ops one two
within 20 "it is there" has '"name":"dev"' l two agent takeover --json
within 40 "it is at work, and what it wrote down goes there as well, half a minute later at most" has '"at"' at two sh -c "cat '$(home_at two)'/standby/dev/home/told/session.jsonl"
first=$(at one sh -c "head -n 1 '$(home_at one)'/agents/dev/home/told/session.jsonl")
within 10 "and that is said" has "sent there as it was" l one show agent/dev
A=$(name_of one dev); isnt "nobody can give it another key at the first now" l one agent rekey dev
off one; off eve
is "the first is lost, and it goes on at the second" l two agent takeover dev
within 10 "it is at work" more_at two
is "with what it wrote down before" has "$first" at two sh -c "head -n 1 '$(home_at two)'/agents/dev/home/told/session.jsonl"
is "as the one others know" [ "$(name_of two dev)" = "$A" ]
is "whose next key is in use" [ "$(l two agent keys dev | wc -l)" -gt 2 ]
node eve
within 30 "what it says is taken by whoever knew it, who was away" l two matter propose --agent dev --to "$(name_of eve ops)" --about code "are you there"
within 30 "and is there" has "are you there" l eve matter --agent ops
node one
within 60 "the first is back, and is told" has "goes on at two" l one agent
isnt "it does nothing there" more_at one
isnt "and is not started there" l one run --as dev -- true
within 30 "what ran there is known to have ended" has "nothing runs" l one ps
is "it goes back when it is told to" l two agent set dev --standby one
within 30 "it is known at the first" has '"name":"dev"' l one agent takeover --json
is "and goes on there" l one agent takeover dev
within 10 "at work" more_at one
within 60 "and no more at the second" has "goes on at one" l two agent
within 10 "where it stopped" [ "$(beats_at one)" -gt 20 ]
within 10 "and does nothing there" still_at two

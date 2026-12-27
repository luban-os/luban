# A laptop is shut for longer than the lease of its agent, which goes on at another computer; and is opened again.
beats='mkdir -p ~/told; while :; do echo "$(date +%s%3N)" >> ~/told/session.jsonl; sleep 0.2; done'
beats_at() { at "$1" sh -c "cat '$(home_at "$1")/agents/dev/home/told/session.jsonl'"; }
more_at() { local was; was=$(beats_at "$1" | tail -n 1); sleep 1; [ "$(beats_at "$1" | tail -n 1)" != "$was" ]; }
node lap home; node desk pub
l desk node set --called desk --listen 0.0.0.0:7411 --at "$(address desk):7411" --lets domain > /dev/null; l lap node set --called lap > /dev/null
owns desk lap
within 20 "the laptop reaches the other" l lap at desk ps
is "its agent goes on there by itself" l lap agent new dev --in confined --when always --standby desk --lease 1m -- sh -c "$beats"
within 20 "it is there" has '"lease":60' l desk agent takeover --json
within 20 "it is at work" more_at lap
sleeps lap; shut=$(now)
within 150 "its lid is shut, and it goes on at the other" more_at desk
echo "  after $((($(now) - shut) / 1000)) s"
wakes lap; opened=$(now)
within 40 "the laptop is opened, and is told" has "goes on at desk" l lap agent
last=$(beats_at lap | tail -n 1)
is "it did something there for $((last > opened ? last - opened : 0)) ms" [ $((last - opened)) -lt 3000 ]
within 10 "and nothing more" has "nothing runs" l lap ps
is "one of them does it" more_at desk

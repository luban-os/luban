# Everybody is away for longer than a card is good for, and than any key lasts that a letter is sealed to; and then for longer than one
# nobody hears of is remembered, which counts the days on which somebody could have heard. What they were to one another they are still.
node hub pub; node ada home; node bob office
l hub node set --called hub --listen 0.0.0.0:7411 --at "$(address hub):7411" > /dev/null
for n in ada bob; do l $n node set --called $n > /dev/null; done
owns hub ada; gives hub - bob; gives bob - hub; l ada node set --lets domain > /dev/null
agent ada helps; agent bob asks; gives ada helps hub bob; gives bob asks ada hub
A=$(name_of ada helps); B=$(name_of bob asks)
says() { l bob matter say "$A" "$1" --agent asks > /dev/null; }
hears() { has "$1" l ada matter --agent helps; }
says "on the first day"; within 20 "a word comes" hears "on the first day"
is "today is today" [ "$(at bob date +%s)" -lt $(($(date +%s) + 3600)) ]
for d in 40 100; do
    later $d
    is "$d days have gone there" [ "$(at bob date +%s)" -gt $(($(date +%s) + d * 86400 - 60)) ]
    says "$d days after"; within 60 "a word comes from one who was known" hears "$d days after"
    within 30 "a computer of the owner's does what is asked for" l hub at ada ps
done
l ada matter say "$B" "and back" --agent helps > /dev/null
within 30 "and one goes back" has "and back" l bob matter --agent asks

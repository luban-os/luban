# Routers forget a connection that nothing passes on, and tell neither end. One does it as those at home do that are hasty; the other
# sooner than anybody says that they are there.
net home forgets 45; net office forgets 10
node hub pub; node ada home; node bob office
l hub node set --called hub --listen 0.0.0.0:7411 --at "$(address hub):7411" > /dev/null
for n in ada bob; do l $n node set --called $n > /dev/null; gives hub - $n; gives $n - hub; agent $n "of-$n"; done
agent hub ops
for n in ada bob; do gives $n "of-$n" hub; gives hub ops $n; done
says() { l hub matter say "$(name_of "$1" "of-$1")" "$2" --agent ops > /dev/null; }
hears() { has "$2" l "$1" matter --agent "of-$1"; }
says ada "the first"; within 20 "a word comes to ada" hears ada "the first"
says bob "the first"; within 240 "a word comes to bob, whose router may have forgotten it by now" hears bob "the first"
sleep 100
began=$(now); says ada "the second"
within 5 "after a hundred quiet seconds one comes at once: somebody said now and then that they are there" hears ada "the second"
says bob "the second"
within 240 "where it was forgotten sooner it comes when that is found out" hears bob "the second"
l bob matter say "$(name_of hub ops)" "I am here" --agent of-bob > /dev/null
within 5 "and the other way at once" has "I am here" l hub matter --agent ops

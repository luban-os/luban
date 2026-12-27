# One computer's clock is an hour ahead. Neither lets the other in, for what proves who somebody is holds for a time; both say why, and
# they reach each other again once it is right.
node hub pub; node ada home
l hub node set --called hub --listen 0.0.0.0:7411 --at "$(address hub):7411" > /dev/null
l ada node set --called ada --lets domain > /dev/null
owns hub ada; agent hub ops; agent ada helps; gives hub ops ada; gives ada helps hub
within 20 "the one does what the other asks for" l hub at ada ps
clock ada +1h
within 60 "at the one with the wrong time it is said" has "that of hub is .* minutes or more behind" l ada node
within 60 "and at the other" has "that of ada is .* minutes or more ahead" l hub node
isnt "it is let in" l hub at ada ps
is "whoever asks is told why" has "another time" l hub at ada ps
l ada matter say "$(name_of hub ops)" "from an hour ahead" --agent helps > /dev/null
within 20 "and of a letter that waits as well" has "held up.*another time" l ada node
clock ada +0s
within 60 "its clock is right, and it is let in" l hub at ada ps
isnt "anything is said of clocks" has "or more" l hub node
within 60 "the letter comes" has "from an hour ahead" l hub matter --agent ops

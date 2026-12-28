# Two owners who are both behind a router, and a node of a third that takes letters for whom it knows. It knows their nodes.
net abroad slow
node post pub; node ada home; node bob abroad
l post node set --called post --listen 0.0.0.0:7411 --at "$(address post):7411" > /dev/null
for n in ada bob; do l $n node set --called $n > /dev/null; gives post - $n; done
agent ada dev; agent bob ops
gives ada dev bob; gives bob ops ada
A=$(name_of ada dev); B=$(name_of bob ops)
I=$(l bob matter propose --agent ops --to "$A" --about code.fix "please look" --json | field in)
within 30 "what is asked for comes to the other" has "$I" l ada matter --agent dev --json
is "it is taken on" l ada matter accept "${I:0:12}" --agent dev
within 30 "and that is heard" has '"state":"working"\|"state":"accepted"' l bob matter "$I" --agent ops --json
off bob; head -c 3000000 /dev/urandom > "$NETS_ROOT/ada/work/fix"
is "given while the other has no power" l ada matter deliver "${I:0:12}" --agent dev --file fix "done"
within 20 "it lies at the third" has '"kept":[1-9]' l post node --json
off post; node post; node bob
within 60 "it comes after both had no power" has '"state":"delivered"' l bob matter "$I" --agent ops --json
isnt "a file between two whom nobody joins" l bob matter "${I:0:12}" --agent ops --save had
is "and why is told" has "neither of the two nodes can be come to" l bob matter "${I:0:12}" --agent ops --save had
l post node set --relays related > /dev/null; for n in ada bob; do l post relation set "$(l $n node --json | field node)" --called $n > /dev/null; done
# Whoever waited at the third while its power was gone says every half a minute that it is there, and by that finds that it is not.
within 45 "the third joins them, once its owner says so" l bob matter "${I:0:12}" --agent ops --save had
is "and the file is the one" cmp "$NETS_ROOT/ada/work/fix" "$NETS_ROOT/bob/work/had/$(sha256sum "$NETS_ROOT/ada/work/fix" | cut -c1-64)"

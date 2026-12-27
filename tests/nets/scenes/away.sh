# A laptop leaves the house, and the computer there is used from a place whose addresses are the same as at home.
named hub.example.org hub; node hub pub; node study home; node lap home
l hub node set --called hub --listen 0.0.0.0:7411 --at hub.example.org:7411 > /dev/null    # by its name: whoever comes looks it up
l study node set --called study --listen 0.0.0.0:7411 --at "$(address study):7411" --lets domain > /dev/null    # an address only the house has
l lap node set --called lap > /dev/null
owns study lap; owns study hub
within 15 "at home" l lap at study ps
within 15 "the laptop has heard of the hub" has hub l lap node
goes lap cafe
within 20 "from the cafe" l lap at study ps
began=$(now); is "a command from there" has "study is here" l lap at study run -- cat "$(there study)/name"
took=$(($(now) - began)); is "$took ms, and nobody waits for an address that says nothing" [ "$took" -lt 2500 ]
is "30 MB come whole" [ "$(l lap at study run -- head -c 30000000 /dev/zero | wc -c)" = 30000000 ]
goes lap home
within 20 "home again" l lap at study ps
sleeps lap; sleep 5; wakes lap office
within 40 "its lid was shut at home and opened at the office" l lap at study ps

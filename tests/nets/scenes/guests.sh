# Two computers of one owner are guests of a network that shows them nobody else. They are in one place and cannot reach each other there;
# a third of the owner's, which everybody can come to, joins them.
net cafe apart
node hub pub; node study cafe; node lap cafe
l hub node set --called hub --listen 0.0.0.0:7411 --at "$(address hub):7411" > /dev/null
l study node set --called study --listen 0.0.0.0:7411 --at "$(address study):7411" --lets domain > /dev/null
l lap node set --called lap > /dev/null
owns hub study; owns hub lap
comes() { at "$1" nc -z -w 2 "$(address "$2")" 7411; }
is "from this place one comes to the third" comes lap hub
isnt "and to the other in the same place" comes lap study
within 30 "it is reached by the third" l lap at study ps
is "what is asked for is done there" has "study is here" l lap at study run -- cat "$(there study)/name"
is "10 MB come whole" [ "$(l lap at study run -- head -c 10000000 /dev/zero | wc -c)" = 10000000 ]
goes lap home; goes study home
within 45 "in one house, where they see each other, it goes on" l lap at study ps

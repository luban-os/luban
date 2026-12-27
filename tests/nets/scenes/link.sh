# Two computers of one owner in one house. Neither says where it is found: they find each other, and again after either is elsewhere.
node study home; node lap home
l study node set --called study --listen 0.0.0.0:7411 --lets domain > /dev/null
l lap node set --called lap > /dev/null    # nobody can come to this one
owns study lap
within 15 "the one that joins finds the other" l lap at study ps
is "what is asked for is done there" has "study is here" l lap at study run -- cat "$(there study)/name"
is "the hour there is the one here" [ "$(at lap date +%z)" = "$(date +%z)" ]
goes study nowhere; renumbered study; goes study home
within 15 "found again at another address" l lap at study ps
off study; node study
within 15 "found again after its power was gone" l lap at study ps

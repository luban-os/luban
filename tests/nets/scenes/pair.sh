# Two computers of one person in one house, as they were bought: neither knows of the other, and nobody types an address. The person has
# both before them, reads the digits at each and says yes at each.
command -v script > /dev/null || { echo "this system has no script, which makes a terminal"; exit 77; }
person() {    # <node>: `luban node pair` at a terminal there, whose keys come from `says`
    mkfifo "$NETS_ROOT/$1/keys"; exec {hand[$1]}<> "$NETS_ROOT/$1/keys"
    WAIT=200 at "$1" script -qfec "$LUBAN node pair --called $1" "$NETS_ROOT/$1/shown" < "$NETS_ROOT/$1/keys" > /dev/null 2>&1 &
}
declare -A hand=()
says() { echo "$2" >&"${hand[$1]}"; }
shown() { tr -d '\r' < "$NETS_ROOT/$1/shown"; }
digits() { shown "$1" | grep -oE '[0-9]{3} [0-9]{3}' | head -n 1; }
same_digits() { local a b; a=$(digits study) b=$(digits lap); echo "$a, $b"; [ -n "$a" ] && [ "$a" = "$b" ]; }
owned() { [ "$(l "$1" node --json | tr -d ' \n' | grep -o '"nodes":\[[^]]*\]' | grep -oE '[0-9a-f]{64}' | wc -l)" = "$2" ]; }
node study home; node lap home
person study; sleep 1; person lap
within 30 "they find each other, and both show the same digits" same_digits
says study y
within 10 "one said yes" has "Waiting for the same" shown study
sleep 1; is "nothing follows from the word of one" owned study 1
is "at neither" owned lap 1
says lap y
within 60 "both said yes, and the first is told" has "lap and this computer are yours" shown study
within 60 "and the second" has "of one owner, whose key is there" shown lap
within 30 "the first is used from the second" has "study is here" l lap at study run -- cat "$(there study)/name"
within 30 "and the second from the first" has "lap is here" l study at lap run -- cat "$(there lap)/name"
goes study nowhere; renumbered study; goes study home
within 30 "found again at another address" l lap at study ps
off study; node study
within 30 "found again after its power was gone" l lap at study ps

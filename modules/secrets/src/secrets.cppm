// luban.secrets: keys and passwords are taken out of text before it goes where it was not, and a mark stands in the
// place of each, `<secret:KIND:xxxx>`. The same secret has the same mark, told by a key of this machine's: nobody gets
// the secret back from the mark, and whoever had the text can put it back.
//
// A secret is known by how it begins, by the name it stands under, or by looking random; the rules are data
// (luban.secrets.rules, and `secrets.toml` in luban's home, which adds to them). A sentence and a file are filtered alike:
// without quotes a value ends at white space, and only a password or the like, on a line `NAME=` of its own, is taken
// with the words that follow it to the end of the line. It does not promise to find every one. A password of plain
// words under no telling name, a key that is all hexadecimal digits, one that is shorter than 32 characters and begins
// like none that is known, one broken over lines, one in a file that is not text: these pass. Where the two cannot be
// had, ordinary code stays as it is and a secret is missed; but in a file a person named for its secrets, where every
// value under a telling name is taken for one, and is hidden wherever else it stands in that file: a plain word or a
// number where it stands as a word of its own. What has fewer than 4 characters is taken for none.
export module luban.secrets;

import std;
export import luban.home;
export import luban.home.terms;

export namespace luban {

struct Secret_rules {
    struct Form {
        std::string kind, begins, after;    // `after`: stands before it
        std::size_t least { 0 };
        std::string header, of;    // the header `after` stands in; what the key is made of
    };
    std::vector<Form>        forms;
    std::vector<std::string> names, env_names, weak_names;    // endings of names that hold a secret, or may
    std::vector<std::string> made_names;    // endings of those whose value a program makes
};

// Luban's rules and what `own`, the text of a person's secrets.toml, adds to them.
std::expected<Secret_rules, Problems> read_secret_rules(std::string_view own);
const Secret_rules&                   secret_rules();    // luban's alone

struct Secret {
    std::string mark, value;
    bool operator==(const Secret&) const = default;
};
struct Filtered {
    std::string         text;
    std::vector<Secret> found;    // what each mark in it stands for, each once
};

// `named`: a person said that there are secrets in it. `known`: what is hidden wherever it stands, whatever stands around it
// and whatever the rules say of it: whoever had a mark may have written other words beside it.
Filtered hidden(std::string_view text, std::string_view key, const Secret_rules& rules = secret_rules(), bool named = false, std::span<const Secret> known = {});
// All of it as one secret.
Filtered all_hidden(std::string_view text, std::string_view key);
// Every mark of `found` that is in the text as it was written, put back.
std::string shown_again(std::string_view text, std::span<const Secret> found);
// What the marks of a text that was given stand for, told by the text it was given from and not by the rules: these may
// be others now.
std::vector<Secret> what_was_hidden(std::string_view given, std::string_view from, std::string_view key);
// The marks written in a text, each once.
std::vector<std::string> marks_in(std::string_view text);
// Which of these stand in a text, in one reading of it.
std::set<std::string_view> those_in(std::string_view text, const std::set<std::string_view>& texts);

// The key of this machine, `secrets.key` in luban's home: 32 random bytes, made once, its owner's alone.
std::expected<std::string, std::string> secrets_key(const Home& home);

}  // namespace luban

module :private;

import luban.secrets.rules;
import luban.home.config;
import luban.sha.sha256;
import mcpplibs.os.file;
import mcpplibs.os.fs;
import mcpplibs.os.random;

namespace luban {

namespace {

constexpr std::string_view kMark = "<secret:";
constexpr std::size_t      kNameMost = 80, kValueMost = 4096, kLineMost = 256, kRandomLeast = 32, kRandomMost = 128, kKey = 32, kKindMost = 32;

bool is_lower(char c) { return c >= 'a' && c <= 'z'; }
bool is_upper(char c) { return c >= 'A' && c <= 'Z'; }
bool is_digit(char c) { return c >= '0' && c <= '9'; }
bool is_alnum(char c) { return is_lower(c) || is_upper(c) || is_digit(c); }
bool is_blank(char c) { return c == ' ' || c == '\t'; }
bool is_hex(char c) { return is_digit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }
// Of a key that is written as one word.
bool of_a_key(char c) { return is_alnum(c) || c == '_' || c == '-' || c == '.'; }
// Of a run of characters that may be random.
bool of_base64(char c) { return is_alnum(c) || c == '+' || c == '/' || c == '=' || c == '_' || c == '-'; }

std::string small(std::string_view text) {
    std::string out {text};
    for (char& c : out)
        if (is_upper(c)) c = static_cast<char>(c - 'A' + 'a');
        else if (c == '-') c = '_';
    return out;
}

// A part of the text that is secret.
struct Span {
    std::size_t      from { 0 }, to { 0 };
    std::string_view kind;
    int              sure { 0 };
};

// The length of the mark that stands at `at`, `<secret:KIND:xxxx>`; none: 0.
std::size_t mark_at(std::string_view text, std::size_t at) {
    if (!text.substr(at).starts_with(kMark)) return 0;
    std::size_t i = at + kMark.size();
    while (i < text.size() && i - at < kMark.size() + kKindMost && (is_alnum(text[i]) || text[i] == '-')) ++i;
    if (i >= text.size() || text[i] != ':') return 0;
    const std::size_t digits = ++i;
    while (i < text.size() && i - digits < 64 && is_hex(text[i])) ++i;
    return i - digits < 4 || i >= text.size() || text[i] != '>' ? 0 : i + 1 - at;
}

// ── by how it begins ─────────────────────────────────────────────────

// Whether what follows the beginning is a key and no words: `sk-spinner-double-bounce` names a style.
bool not_words(std::string_view rest) {
    std::size_t length = 0;
    bool        other  = false;
    for (const char c : rest.substr(0, kNameMost * 2)) {
        if (c == '-' || c == '_' || c == '.') {
            length = 0, other = false;
            continue;
        }
        other = other || !is_lower(c);
        if (++length >= 8 && other) return true;
    }
    return false;
}

bool of_capitals(char c) { return is_upper(c) || is_digit(c); }

// Whether `after`, at `at`, stands in the header of that name.
bool in_header(std::string_view text, std::size_t at, std::string_view header) {
    constexpr std::size_t kBack = 48;
    auto before = text.substr(at - std::min(at, kBack), std::min(at, kBack));
    if (const auto line = before.rfind('\n'); line != before.npos) before.remove_prefix(line + 1);
    return small(before).contains(header);
}

// Whether `value`, at `from`, is made as its form says.
bool made_of(std::string_view text, std::size_t from, std::string_view value, const Secret_rules::Form& form) {
    if (form.of == "base64") return std::ranges::all_of(value, [](char c) { return is_alnum(c) || c == '+' || c == '/' || c == '='; });
    if (form.of != "capitals") return true;
    const auto of_a_word = [&](std::size_t i) { return i < text.size() && (is_alnum(text[i]) || text[i] == '_'); };
    return value.size() == form.least && std::ranges::all_of(value, of_capitals) && !of_a_word(from + value.size()) && !(from > 0 && text[from - 1] == '_');
}

// A run of characters that was read to its end: none of it is read again for another beginning within it.
struct Read_run {
    std::size_t from { 0 }, to { 0 };
    // Where the run of those `is` that holds `at` ends.
    template <class Is>
    std::size_t end(std::string_view text, std::size_t at, const Is& is) {
        if (at >= from && at < to) return to;
        from = at, to = at;
        while (to < text.size() && is(text[to])) ++to;
        return to;
    }
};

void by_form(std::string_view text, std::size_t at, const Secret_rules& rules, Read_run& words, Read_run& wide, std::vector<Span>& out) {
    for (const auto& form : rules.forms) {
        std::size_t from = at;
        if (!form.after.empty()) {
            if (!text.substr(at).starts_with(form.after) || (!form.header.empty() && !in_header(text, at, form.header))) continue;
            from += form.after.size();
        }
        if (!text.substr(from).starts_with(form.begins)) continue;
        const std::size_t begun = from + form.begins.size();
        // A word of capitals has its length: what stands after it is looked at, not taken.
        std::size_t       to    = form.of == "capitals" ? std::min(from + form.least, text.size())
                                  : form.after.empty()  ? words.end(text, begun, of_a_key)
                                                        : wide.end(text, begun, [](char c) { return of_a_key(c) || of_base64(c); });
        to                      = std::min(std::max(to, begun), from + kValueMost);
        while (to > from && text[to - 1] == '.') --to;
        const auto value = text.substr(from, to - from);
        if (value.size() < form.least || !made_of(text, from, value, form) || !not_words(value.substr(std::min(value.size(), form.begins.size())))) continue;
        // A web token has three parts, and its first is short.
        if (const auto dot = value.substr(0, kLineMost * 2).find('.'); form.kind == "jwt" && (dot == value.npos || value.find('.', dot + 1) == value.npos)) continue;
        out.push_back({from, to, form.kind, 3});
        return;
    }
}

// A private key written as PEM or PGP write one: what stands between its two lines. A block of any other kind is
// public, and is not looked through for what is random. Gives where to go on.
std::size_t by_block(std::string_view text, std::size_t at, std::vector<Span>& out, std::vector<Span>& open) {
    constexpr std::string_view kBegin = "-----BEGIN ", kEnd = "-----END ";
    const auto head = at + kBegin.size();
    const auto rule = text.substr(head, 64).find("-----");
    if (rule == std::string_view::npos) return head;
    std::size_t       from = head + rule + 5;
    const bool        secret = text.substr(head, rule).contains("PRIVATE KEY");
    const std::size_t end    = text.find(kEnd, from);
    std::size_t       to     = end == std::string_view::npos ? text.size() : end;
    const std::size_t next   = to;
    if (!secret) {
        open.push_back({from, to, {}, 0});
        return next;
    }
    // The line breaks at its ends stay, as they are or as a string writes them.
    const auto part = [&] { return text.substr(from, to - from); };
    while (part().starts_with('\r') || part().starts_with('\n')) ++from;
    while (part().starts_with("\\n") || part().starts_with("\\r")) from += 2;
    while (part().ends_with('\r') || part().ends_with('\n')) --to;
    while (part().ends_with("\\n") || part().ends_with("\\r")) to -= 2;
    if (to > from) out.push_back({from, to, "private-key", 4});
    return next;
}

// ── by the name it stands under ──────────────────────────────────────

bool ends_in(std::string_view name, const std::vector<std::string>& endings) {
    return std::ranges::any_of(endings, [&](const std::string& e) { return name.ends_with(e); });
}

// Words that stand where a value would and are none.
bool is_placeholder(std::string_view value) {
    constexpr std::string_view kNone[] = {"true", "false", "null", "none", "nil", "undefined", "yes", "no", "empty",
                                          "required", "optional", "redacted", "string", "str", "secret", "password", "token",
                                          "base64", "utf8", "md5", "sha1", "sha256", "sha512", "bearer"};
    // A reference to another, a range of versions, a blank to fill in.
    if (std::string_view{"<>=^~${%*"}.contains(value.front())) return true;
    if (value.contains("${") || value.contains("{{") || value.contains("...") || value.contains("…")) return true;
    if (std::ranges::all_of(value, [&](char c) { return c == value.front(); })) return true;
    const auto word = small(value);
    if (word.starts_with("your_")) return true;
    // A type of numbers: `u32`, `int64_t`.
    auto number = std::string_view{word};
    for (const auto prefix : {"uint", "int", "i", "u", "f"})
        if (number.starts_with(prefix)) {
            number.remove_prefix(std::string_view{prefix}.size());
            if (number.ends_with("_t")) number.remove_suffix(2);
            if (number == "8" || number == "16" || number == "32" || number == "64") return true;
            break;
        }
    return std::ranges::contains(kNone, word);
}

bool has_digit(std::string_view v) { return std::ranges::any_of(v, is_digit); }
bool has_letter(std::string_view v) { return std::ranges::any_of(v, [](char c) { return is_lower(c) || is_upper(c); }); }

// The password of `scheme://user:password@host`.
void by_address(std::string_view text, std::size_t at, std::vector<Span>& out) {
    const std::size_t from  = at + 3;
    std::size_t       colon = 0;
    for (std::size_t i = from; i < text.size() && i < from + 256; ++i) {
        const char c = text[i];
        if (c == '/' || c == '"' || c == '\'' || c == '<' || c == '>' || is_blank(c) || c == '\n') return;
        if (c == ':' && colon == 0) colon = i;
        if (c != '@') continue;
        if (colon == 0 || i - colon < 4) return;
        if (!is_placeholder(text.substr(colon + 1, i - colon - 1))) out.push_back({colon + 1, i, "key", 2});
        return;
    }
}

// Whether a value only says its name again: `idToken: "IdToken"`.
bool same_word(std::string_view value, std::string_view name) {
    auto a = small(value), b = small(name);
    std::erase(a, '_');
    std::erase(b, '_');
    return a == b;
}

// Whether a value is told from what stands around it. A word of letters and a number are parts of others: they are looked for
// where they stand by themselves.
bool tells_apart(std::string_view value) {
    const bool letters = std::ranges::all_of(value, [](char c) { return is_lower(c) || is_upper(c); });
    return value.size() >= (letters ? 16u : 6u) && !std::ranges::all_of(value, is_digit);
}

// A member of something, as code names it: `args.password`.
bool is_a_member(std::string_view value) {
    const auto begins = [](auto part) { return !part.empty() && !is_digit(*part.begin()); };
    return value.contains('.') && std::ranges::all_of(value, [](char c) { return is_alnum(c) || c == '_' || c == '.'; }) && std::ranges::all_of(value | std::views::split('.'), begins);
}

// A name or a number as code and tools write them: words of letters, each with a few digits after it at most, and
// numbers, joined by `_`, `-` or `.`: `user.id`, `deps-v2`, `response2`. What is made at random mixes the two.
bool is_a_name(std::string_view value) {
    std::size_t letters = 0, digits = 0;
    for (const char c : value) {
        if (c == '_' || c == '-' || c == '.') letters = 0, digits = 0;
        else if (is_digit(c)) {
            if (++digits > 4 && letters > 0) return false;
        } else if (!(is_lower(c) || is_upper(c)) || digits > 0 || ++letters > 24) return false;
    }
    return !value.empty();
}

// What the name a value stands under says of it.
struct Under {
    std::string_view name;
    bool             line { false };    // the whole line is `NAME=value`
    bool             weak { false };    // much that is no secret is named so
    bool             made { false };    // a program makes what is kept under it
    bool             named { false };   // in a file a person named: what may be one is
};

// Whether the first word of a line is an argument in code and the line goes on as code does: `password=password,`.
bool is_an_argument(std::string_view word, std::string_view rest) {
    std::size_t size = word.size();
    while (size > 0 && (word[size - 1] == ',' || word[size - 1] == ')')) --size;
    return size < word.size() && is_a_name(word.substr(0, size)) && (rest.empty() || rest.contains('='));
}

// Where the name that ends before `at` begins and ends; nothing where no name stands there.
std::optional<std::pair<std::size_t, std::size_t>> name_before(std::string_view text, std::size_t at) {
    std::size_t to = at;
    for (std::size_t n = 0; to > 0 && is_blank(text[to - 1]) && n < kNameMost; ++n) --to;
    if (to > 0 && (text[to - 1] == '"' || text[to - 1] == '\'')) --to;
    std::size_t from = to;
    while (from > 0 && of_a_key(text[from - 1]) && to - from < kNameMost) --from;
    if (from == to) return std::nullopt;
    return std::pair{from, to};
}

// Whether a name begins its line, as in a file of variables or a line of a shell.
bool begins_a_line(std::string_view text, std::size_t line, std::size_t name) {
    if (name - line > kLineMost) return false;
    auto before = text.substr(line, name - line);
    while (!before.empty() && is_blank(before.front())) before.remove_prefix(1);
    return before.empty() || before == "export " || before == "set " || before == "ENV ";
}

// A variable of an environment, written as one is, in a sentence too: `DB_PASSWORD="..."`.
bool is_a_variable(std::string_view name) {
    return std::ranges::all_of(name, [](char c) { return is_upper(c) || is_digit(c) || c == '_'; }) && std::ranges::any_of(name, is_upper);
}

// The value that begins at `from`, under a name. Gives where to go on.
std::size_t value_at(std::string_view text, std::size_t from, const Under& under, std::vector<Span>& out) {
    const auto [name, line, weak, made, named] = under;
    const char quote = from < text.size() ? text[from] : '\0';
    if (quote == '"' || quote == '\'' || quote == '`') {
        const std::size_t first = from + 1;
        std::size_t       to    = first;
        while (to < text.size() && to - first < kValueMost && text[to] != quote && text[to] != '\n') to += text[to] == '\\' && to + 1 < text.size() ? 2 : 1;
        if (to >= text.size() || text[to] != quote) return std::min(to, text.size());
        const auto value = text.substr(first, to - first);
        if (value.size() < 4 || is_placeholder(value) || same_word(value, name) || (weak && is_a_name(value))) return to;
        // In code a string under such a name is often a name itself, a label or a place.
        const bool mixed = has_letter(value) && (has_digit(value) || value.size() >= 16 || std::ranges::any_of(value, [](char c) { return std::string_view{"!@#$%^&*+=~?"}.contains(c); }));
        const bool place = value.starts_with('/') || value.starts_with("./") || value.starts_with("http");
        if (line || (value.size() >= 6 && mixed && !place && !value.contains(' ') && !value.contains("\\n"))) out.push_back({first, to, "key", 1});
        return to;
    }
    // The word of a scheme stands before what a program made and is none of it: `TOKEN=Bearer ...`.
    if (line && made)
        for (const std::string_view scheme : {"Bearer ", "Basic ", "Token "})
            if (text.substr(from).starts_with(scheme)) {
                from += scheme.size();
                break;
            }
    std::size_t to = from;
    if (line) {
        // A word of the line, or all of it up to a comment where a person may have written words.
        const auto ends = [&](std::size_t i) { return text[i] == '\n' || (text[i] == '#' && i > from && is_blank(text[i - 1])); };
        while (to < text.size() && to - from < kValueMost && !ends(to) && !is_blank(text[to]) && text[to] != '\r') ++to;
        const auto  word = text.substr(from, to - from);
        std::size_t all  = to;
        while (all < text.size() && all - from < kValueMost && !ends(all)) ++all;
        const std::size_t next = all;
        while (all > from && (is_blank(text[all - 1]) || text[all - 1] == '\r')) --all;
        if (is_an_argument(word, text.substr(to, all - to))) return to;
        const std::size_t end   = made || weak ? to : all;
        const auto        value = text.substr(from, end - from);
        const bool        words = made && is_a_name(value) && value.find_first_of("-_.") != value.npos;    // `deploy-main`
        const bool        code  = value.contains('(') || value.ends_with(';') || value.starts_with('[') || (!named && (words || is_a_member(value)));
        if (value.size() >= 4 && !code && !is_placeholder(value) && !same_word(value, name) && !(weak && is_a_name(value))) out.push_back({from, end, "key", 1});
        return std::max(made || weak ? to : next, from);
    }
    constexpr std::string_view kEnds = " \t\r\n,;()[]{}<>\"'`";
    while (to < text.size() && to - from < kValueMost && !kEnds.contains(text[to])) ++to;
    const auto value = text.substr(from, to - from);
    // What goes on with a bracket is a call, a list or a type; with a point, a member of something.
    const bool code = (to < text.size() && std::string_view{"([<{"}.contains(text[to])) || value.contains('.') || value.contains("::") || value.contains("->") ||
                      value.ends_with(':') || value.starts_with('&') || value.starts_with('*') || value.starts_with('/');
    if (value.size() >= 6 && !code && has_digit(value) && has_letter(value) && !(made && is_a_name(value)) && !is_placeholder(value) && !same_word(value, name))
        out.push_back({from, to, "key", 1});
    return to;
}

// `name = value`, `name: value`, `"name": "value"`, `name := value`. `at` is the `=` or `:`; gives where to go on.
std::size_t by_name(std::string_view text, std::size_t at, std::size_t line, const Secret_rules& rules, bool a_person_named_it, std::vector<Span>& out) {
    const char c = text[at], next = at + 1 < text.size() ? text[at + 1] : '\0', last = at > 0 ? text[at - 1] : '\0';
    // Comparisons, arrows, scopes and the operators that end in `=`.
    if (next == '=' || (c == '=' && (next == '>' || std::string_view{"=!<>+-*/|&^%"}.contains(last)))) return at + 1;
    if (c == ':' && (next == ':' || last == ':')) return at + 1;
    std::size_t end = c == '=' && last == ':' ? at - 1 : at;
    const auto  found = name_before(text, end);
    if (!found) return at + 1;
    const auto [from, to] = *found;
    const auto said = text.substr(from, to - from);
    const auto name = small(said);
    std::size_t value = at + 1;
    while (value < text.size() && is_blank(text[value])) ++value;
    const bool assigns = c == '=' && to == at && value == at + 1;
    const bool begins  = a_person_named_it || (assigns && begins_a_line(text, line, from));
    const bool told = ends_in(name, rules.names), kept = !name.contains("public");
    const bool also = begins && kept && ends_in(name, rules.env_names);
    const bool weak = !told && !also && begins && kept && ends_in(name, rules.weak_names);
    if (!told && !also && !weak) return at + 1;
    // A variable in quotes is an assignment wherever it stands.
    const bool quoted = value < text.size() && (text[value] == '"' || text[value] == '\'');
    const Under under {name, begins || (assigns && quoted && is_a_variable(said)), weak, ends_in(name, rules.made_names), a_person_named_it};
    return std::max(value_at(text, value, under, out), at + 1);
}

// `machine example.com login me password s3cret`, as `.netrc` writes it.
void by_netrc(std::string_view text, std::size_t at, std::size_t line, std::vector<Span>& out) {
    const auto begin  = std::max(line, at > kLineMost ? at - kLineMost : 0);
    const auto before = text.substr(begin, at - begin);
    const auto blank  = begin == line && std::ranges::all_of(before, is_blank);
    if (!blank && !(before.contains("machine ") || before.contains("login "))) return;
    std::size_t from = at + std::string_view{"password "}.size();
    while (from < text.size() && is_blank(text[from])) ++from;
    std::size_t to = from;
    while (to < text.size() && to - from < kValueMost && !is_blank(text[to]) && text[to] != '\n' && text[to] != '\r') ++to;
    const auto value = text.substr(from, to - from);
    // A sentence goes on after its next word.
    std::size_t rest = to;
    while (rest < text.size() && is_blank(text[rest])) ++rest;
    const bool ends = rest >= text.size() || text[rest] == '\n' || text[rest] == '\r' || text.substr(rest).starts_with("account ") || text.substr(rest).starts_with("machine ");
    if (ends && value.size() >= 4 && !is_placeholder(value) && (!blank || has_digit(value))) out.push_back({from, to, "key", 1});
}

// ── by looking random ────────────────────────────────────────────────

// A word of a name in code or in a page: `image`, `clipPath`.
bool is_a_word(std::string_view part) {
    if (part.size() < 5 || !is_lower(part.front())) return false;
    for (std::size_t i = 0; i < part.size(); ++i)
        if (!is_lower(part[i]) && !(is_upper(part[i]) && i + 1 < part.size() && is_lower(part[i + 1]))) return false;
    return true;
}

// Letters of both sizes and digits that change place often. Words, paths, names in code, digests and identifiers of
// things do not.
bool looks_random(std::string_view v) {
    if (v.size() < kRandomLeast || v.size() > kRandomMost) return false;
    for (const auto known : {"sha1-", "sha256-", "sha384-", "sha512-", "md5-", "AAAA", "eyJ", "_Z", "//"})
        if (v.starts_with(known)) return false;
    std::size_t lower = 0, upper = 0, digits = 0, changes = 0, slashes = 0, joins = 0, run = 0, longest = 0;
    bool        hex = true;
    int         was = -1;
    for (const char c : v) {
        hex = hex && (is_hex(c) || c == '-' || c == '/');
        slashes += c == '/';
        joins += c == '-' || c == '_';
        const int now = is_lower(c) ? 0 : is_upper(c) ? 1 : is_digit(c) ? 2 : -1;
        if (now < 0) {
            run = 0, was = -1;
            continue;
        }
        lower += now == 0, upper += now == 1, digits += now == 2;
        changes += was >= 0 && was != now;
        run     = was == now ? run + 1 : 1;
        longest = std::max(longest, now == 2 ? 0 : run);
        was     = now;
    }
    for (const auto part : v | std::views::split('-'))
        if (is_a_word(std::string_view{part})) return false;
    const auto all = lower + upper + digits;
    return !hex && slashes <= 2 && joins <= 4 && lower >= 3 && upper >= 3 && digits >= 3 && longest < 8 && changes * 100 >= all * 40;
}

// A line that is nothing but base64 beside another such line is a piece of something long: a certificate, a picture.
bool in_a_block(std::string_view text, std::size_t from) {
    // The line that holds `at`, where it is all base64 and long: its beginning and end.
    const auto whole = [&](std::size_t at) -> std::optional<std::pair<std::size_t, std::size_t>> {
        std::size_t begin = at, end = at;
        while (begin > 0 && text[begin - 1] != '\n' && at - begin <= kLineMost) --begin;
        while (end < text.size() && text[end] != '\n' && end - begin <= kLineMost) ++end;
        if (end - begin > kLineMost) return std::nullopt;
        auto line = text.substr(begin, end - begin);
        while (!line.empty() && (line.back() == '\r' || is_blank(line.back()))) line.remove_suffix(1);
        while (!line.empty() && is_blank(line.front())) line.remove_prefix(1);
        if (line.size() < 40 || !std::ranges::all_of(line, of_base64)) return std::nullopt;
        return std::pair{begin, end};
    };
    const auto here = whole(from);
    if (!here) return false;
    return (here->first > 0 && whole(here->first - 1)) || (here->second + 1 < text.size() && whole(here->second + 1));
}

void by_chance(std::string_view text, std::span<const Span> open, std::vector<Span>& out) {
    std::size_t skip = 0;    // of `open`, in order
    for (std::size_t from = 0; from < text.size();) {
        if (!of_base64(text[from])) {
            ++from;
            continue;
        }
        std::size_t to = from;
        while (to < text.size() && of_base64(text[to])) ++to;
        // `NAME=value` is looked at as its value.
        std::size_t start = from;
        for (std::size_t i = from; i + 1 < to; ++i)
            if (text[i] == '=' && text[i + 1] != '=') start = i + 1;
        const std::size_t next = to;
        const auto        value  = text.substr(start, to - start);
        const auto        before = text.substr(0, from);
        while (skip < open.size() && open[skip].to <= start) ++skip;
        const bool within = skip < open.size() && open[skip].from <= start;
        // Part of an address or a name of a file, a digest as a lock file writes one, a picture written into text.
        const bool part = (from > 0 && (text[from - 1] == '.' || text[from - 1] == '%')) ||
                          (to + 1 < text.size() && text[to] == '.' && is_alnum(text[to + 1])) || before.ends_with("h1:") || before.ends_with("base64,");
        if (!within && !part && looks_random(value) && !in_a_block(text, start)) out.push_back({start, to, "key", 0});
        from = next;
    }
}

// ── the marks ────────────────────────────────────────────────────────

std::string digest_keyed(std::string_view key, std::string_view what) {
    const auto digest = [](std::string_view a, std::string_view b) {
        luban::sha256::Hasher hash;
        hash.update(a.data(), a.size());
        hash.update(b.data(), b.size());
        return hash.hex_digest();
    };
    std::string inner(64, '\x36'), outer(64, '\x5c');
    const auto  short_key = key.substr(0, 64);
    for (std::size_t i = 0; i < short_key.size(); ++i) inner[i] ^= short_key[i], outer[i] ^= short_key[i];
    const auto first = digest(inner, what);
    std::string bytes;
    for (std::size_t i = 0; i + 1 < first.size(); i += 2) {
        std::uint8_t byte = 0;
        std::from_chars(first.data() + i, first.data() + i + 2, byte, 16);
        bytes += static_cast<char>(byte);
    }
    return digest(outer, bytes);
}

}  // namespace

std::expected<Secret_rules, Problems> read_secret_rules(std::string_view own) {
    Secret_rules out;
    Problems     wrong;
    for (const auto text : {kSecrets, own}) {
        Written file {text};
        for (auto& one : file.tables("form")) {
            Secret_rules::Form form {.kind = one.word("kind").value_or("key"), .begins = one.word("begins").value_or(""),
                                     .after = one.word("after").value_or(""), .least = one.number("least").value_or(0),
                                     .header = small(one.word("header").value_or("")), .of = one.word("of").value_or("")};
            if (form.begins.empty() && form.after.empty()) one.say("begins", "is not stated");
            if (form.least < 8) one.say("least", "is less than 8");
            if (!std::ranges::all_of(form.kind, [](char c) { return is_alnum(c) || c == '-'; })) one.say("kind", "has other than letters, digits and `-`");
            if (form.kind.size() > kKindMost) one.say("kind", std::format("is longer than {} characters", kKindMost));
            if (!form.of.empty() && form.of != "capitals" && form.of != "base64") one.say("of", "is neither `capitals` nor `base64`");
            out.forms.push_back(std::move(form));
        }
        for (const auto& [word, into] : {std::pair{"names", &out.names}, std::pair{"env_names", &out.env_names},
                                         std::pair{"weak_names", &out.weak_names}, std::pair{"made_names", &out.made_names}})
            for (auto& one : file.words(word).value_or(std::vector<std::string>{})) into->push_back(std::move(one));
        for (auto& p : file.problems()) {
            p.where = std::format("secrets.toml: {}", p.where);
            wrong.push_back(std::move(p));
        }
    }
    if (!wrong.empty()) return std::unexpected(std::move(wrong));
    return out;
}

const Secret_rules& secret_rules() {
    static const Secret_rules rules = read_secret_rules("").value_or(Secret_rules{});
    return rules;
}

namespace {

// In their order, those that overlap or touch as one, of the kind that is surer. What follows a mark tells where the secret
// ended: a mark that was there already and stands right behind one goes with it.
std::vector<Span> joined(std::vector<Span> spans, std::string_view text) {
    std::ranges::sort(spans, [](const Span& a, const Span& b) { return a.from != b.from ? a.from < b.from : a.sure > b.sure; });
    std::vector<Span> out;
    for (auto s : spans) {
        if (s.to <= s.from) continue;
        for (std::size_t mark = 1; mark != 0; s.to += mark) mark = s.to < text.size() ? mark_at(text, s.to) : 0;
        if (out.empty() || s.from > out.back().to) out.push_back(s);
        else {
            if (s.sure > out.back().sure) out.back().kind = s.kind, out.back().sure = s.sure;
            out.back().to = std::max(out.back().to, s.to);
        }
    }
    return out;
}

constexpr std::size_t kFirst = 4;    // no text that is looked for is shorter

// Each place where one of these stands, found in one reading of the text, however many there are and however alike they begin.
template <class Found>
void wherever(std::string_view text, std::ranges::input_range auto&& these, Found&& found) {
    std::vector<std::string_view> all;    // in their order: those that begin another stand before it
    for (const std::string_view one : these)
        if (one.size() >= kFirst) all.push_back(one);
    if (all.empty()) return;
    std::ranges::sort(all);
    all.erase(std::ranges::unique(all).begin(), all.end());
    std::unordered_set<std::string_view> begin;    // what they begin with: whatever does not is passed over
    std::array<bool, 256>                first {};
    constexpr auto                       kNone = std::string_view::npos;
    std::vector<std::size_t>             shorter(all.size(), kNone), open;    // of each the longest other that begins it
    for (std::size_t i = 0; i < all.size(); ++i) {
        begin.insert(all[i].substr(0, kFirst));
        first[static_cast<unsigned char>(all[i].front())] = true;
        while (!open.empty() && !all[i].starts_with(all[open.back()])) open.pop_back();
        if (!open.empty()) shorter[i] = open.back();
        open.push_back(i);
    }
    for (std::size_t at = 0; at + kFirst <= text.size(); ++at) {
        if (!first[static_cast<unsigned char>(text[at])] || !begin.contains(text.substr(at, kFirst))) continue;
        // Of all that the text goes on with here, the longest is the last not after it, or begins that.
        const auto rest  = text.substr(at);
        const auto after = static_cast<std::size_t>(std::ranges::upper_bound(all, rest) - all.begin());
        for (auto i = after == 0 ? kNone : after - 1; i != kNone; i = shorter[i])
            if (rest.starts_with(all[i])) found(at, all[i]);
    }
}

// Whether what stands there is a word of its own, and no part of a longer one.
bool stands_alone(std::string_view text, std::size_t at, std::size_t length) {
    const auto of_a_word = [&](std::size_t i) { return i < text.size() && (is_alnum(text[i]) || text[i] == '_' || text[i] == '-'); };
    return !(at > 0 && of_a_word(at - 1)) && !of_a_word(at + length);
}

// By the rules: what stands in the text says that it is one.
std::vector<Span> by_rules(std::string_view text, const Secret_rules& rules, bool named) {
    // Which characters a form begins with: the others are passed over.
    std::array<bool, 256> begins {};
    for (const auto& form : rules.forms) {
        const auto& first = form.after.empty() ? form.begins : form.after;
        if (!first.empty()) begins[static_cast<unsigned char>(first.front())] = true;
    }
    std::vector<Span> spans, open;
    Read_run          words, wide;
    std::size_t       line = 0, names = 0, block = 0;    // how far names and blocks have been read
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (c == '\n') {
            line = i + 1;
            continue;
        }
        // A mark that is there already stands for no secret.
        if (const auto mark = c == '<' ? mark_at(text, i) : 0; mark != 0) {
            i += mark - 1;
            continue;
        }
        if (begins[static_cast<unsigned char>(c)] && (i == 0 || !is_alnum(text[i - 1]) || (i > 1 && text[i - 2] == '\\'))) by_form(text, i, rules, words, wide, spans);
        if (c == '-' && i >= block && text.substr(i).starts_with("-----BEGIN ")) block = by_block(text, i, spans, open);
        else if (c == ':' && text.substr(i).starts_with("://")) by_address(text, i, spans);
        if ((c == '=' || c == ':') && i >= names) names = by_name(text, i, line, rules, named, spans);
        if (c == 'p' && text.substr(i).starts_with("password ") && (i == 0 || is_blank(text[i - 1]) || text[i - 1] == '\n')) by_netrc(text, i, line, spans);
    }
    by_chance(text, open, spans);
    return joined(std::move(spans), text);
}

}  // namespace

Filtered hidden(std::string_view text, std::string_view key, const Secret_rules& rules, bool named, std::span<const Secret> known) {
    // What a file that is not text holds is left as it is, but for what is known.
    auto one = text.contains('\0') ? std::vector<Span>{} : by_rules(text, rules, named);
    struct Also {
        Span is;
        bool alone { false };    // where it stands as a word of its own
    };
    std::map<std::string_view, Also> everywhere;    // by the value
    for (const auto& secret : known)
        if (secret.mark.size() > kMark.size()) everywhere.emplace(secret.value, Also{{0, 0, std::string_view{secret.mark}.substr(kMark.size(), secret.mark.rfind(':') - kMark.size()), 2}});
    if (named)
        for (const auto& s : one) {
            const auto value = text.substr(s.from, s.to - s.from);
            everywhere.emplace(value, Also{s, !tells_apart(value)});
        }
    if (!everywhere.empty()) {
        wherever(text, everywhere | std::views::keys, [&](std::size_t at, std::string_view value) {
            const auto& [is, alone] = everywhere.at(value);
            if (!alone || stands_alone(text, at, value.size())) one.push_back({at, at + value.size(), is.kind, is.sure});
        });
        one = joined(std::move(one), text);
    }

    // Each secret once, by its kind and its keyed digest; a mark grows where two would be the same.
    std::map<std::string_view, std::pair<std::string_view, std::string>> secrets;    // value -> kind, digest
    for (const auto& s : one) {
        const auto value = text.substr(s.from, s.to - s.from);
        if (!secrets.contains(value)) secrets.emplace(value, std::pair{s.kind, digest_keyed(key, value)});
    }
    std::map<std::string_view, std::string> marks;
    std::vector<std::string_view>           unmarked;
    const auto                              there = marks_in(text) | std::ranges::to<std::set<std::string>>();    // none of these is given again
    for (const auto& [value, _] : secrets) unmarked.push_back(value);
    for (std::size_t length = 4; !unmarked.empty(); length += 2) {
        std::map<std::string, std::vector<std::string_view>> by_mark;
        for (const auto value : unmarked) {
            const auto& [kind, digest] = secrets.at(value);
            by_mark[std::format("{}{}:{}>", kMark, kind, std::string_view{digest}.substr(0, length))].push_back(value);
        }
        unmarked.clear();
        for (const auto& [mark, values] : by_mark)
            if ((values.size() == 1 && !there.contains(mark)) || length >= 64) marks.emplace(values.front(), mark);
            else unmarked.append_range(values);
    }

    Filtered    out;
    std::size_t done = 0;
    std::set<std::string_view> told;
    for (const auto& s : one) {
        const auto value = text.substr(s.from, s.to - s.from);
        const auto& mark = marks.at(value);
        out.text.append(text.substr(done, s.from - done));
        out.text += mark;
        done = s.to;
        if (told.insert(value).second) out.found.push_back({mark, std::string{value}});
    }
    out.text.append(text.substr(done));
    return out;
}

Filtered all_hidden(std::string_view text, std::string_view key) {
    if (text.empty()) return {};
    auto mark = std::format("{}file:{}>", kMark, std::string_view{digest_keyed(key, text)}.substr(0, 16));
    return {mark, {{mark, std::string{text}}}};
}

std::string shown_again(std::string_view text, std::span<const Secret> found) {
    std::map<std::string_view, std::string_view> values;
    std::size_t                                  longest = 0;
    for (const auto& s : found) values.emplace(s.mark, s.value), longest = std::max(longest, s.mark.size());
    std::string out;
    std::size_t done = 0;
    for (auto at = text.find(kMark); at != std::string_view::npos; at = text.find(kMark, at + 1)) {
        const auto end = text.substr(at, longest).find('>');
        if (end == std::string_view::npos) continue;
        const auto value = values.find(text.substr(at, end + 1));
        if (value == values.end()) continue;
        out.append(text.substr(done, at - done));
        out.append(value->second);
        done = at + end + 1;
    }
    out.append(text.substr(done));
    return out;
}

std::vector<Secret> what_was_hidden(std::string_view given, std::string_view from, std::string_view key) {
    std::vector<Secret>        out;
    std::set<std::string_view> told;
    std::size_t g = 0, f = 0;    // as far as both have been read
    while (g < given.size()) {
        auto at = given.find(kMark, g);
        while (at != given.npos && mark_at(given, at) == 0) at = given.find(kMark, at + 1);
        const auto before = given.substr(g, at == given.npos ? at : at - g);
        if (from.substr(f, before.size()) != before) return out;    // not given from that
        f += before.size();
        if (at == given.npos) return out;
        const auto mark = given.substr(at, mark_at(given, at));
        g = at + mark.size();
        // A mark that was written there already stands for itself.
        if (from.substr(f).starts_with(mark)) {
            f += mark.size();
            continue;
        }
        // The secret ends where what follows the mark goes on; that it is this one its digest says.
        auto next = given.find(kMark, g);
        while (next != given.npos && mark_at(given, next) == 0) next = given.find(kMark, next + 1);
        const auto after  = given.substr(g, std::min<std::size_t>(next == given.npos ? given.size() - g : next - g, 64));
        const auto digest = mark.substr(mark.rfind(':') + 1, mark.size() - mark.rfind(':') - 2);
        std::size_t end = after.empty() ? from.size() : from.find(after, f + 1);
        while (end != from.npos && end <= from.size() && !digest_keyed(key, from.substr(f, end - f)).starts_with(digest)) end = after.empty() || end == from.size() ? from.npos : from.find(after, end + 1);
        if (end == from.npos) return out;
        if (told.insert(mark).second) out.push_back({std::string{mark}, std::string{from.substr(f, end - f)}});
        f = end;
    }
    return out;
}

std::vector<std::string> marks_in(std::string_view text) {
    std::vector<std::string> out;
    std::set<std::string_view> seen;
    for (auto at = text.find(kMark); at != std::string_view::npos; at = text.find(kMark, at + 1))
        if (const auto mark = text.substr(at, mark_at(text, at)); !mark.empty() && seen.insert(mark).second) out.emplace_back(mark);
    return out;
}

std::set<std::string_view> those_in(std::string_view text, const std::set<std::string_view>& texts) {
    std::set<std::string_view> out;
    wherever(text, texts, [&](std::size_t, std::string_view one) { out.insert(one); });
    return out;
}

std::expected<std::string, std::string> secrets_key(const Home& home) {
    namespace os = mcpplibs::os;
    const auto file = home.root / "secrets.key";
    for (int tries = 0; tries < 2; ++tries) {
        const auto there = read_file(file);
        if (!there) return std::unexpected(std::format("{}: {}", file.string(), there.error()));
        if (*there) {
            if ((*there)->size() != kKey) return std::unexpected(std::format("{} is not a key of {} bytes", file.string(), kKey));
            return **there;
        }
        std::array<std::byte, kKey> bytes {};
        if (const auto filled = os::random::fill(bytes); !filled) return std::unexpected(filled.error().message());
        std::error_code ignored;
        std::filesystem::create_directories(home.root, ignored);
        // Written whole beside its name and then given it: of two that make one, the first stays.
        auto beside = file;
        beside += std::format(".{:02x}{:02x}{:02x}{:02x}", std::to_integer<int>(bytes[0]), std::to_integer<int>(bytes[1]), std::to_integer<int>(bytes[2]), std::to_integer<int>(bytes[3]));
        {
            auto made = os::file::open(beside, {.read = false, .write = true, .create = true, .truncate = true, .append = false});
            if (!made) return std::unexpected(std::format("{}: {}", beside.string(), made.error().message()));
            if (const auto wrote = made->write({reinterpret_cast<const char*>(bytes.data()), bytes.size()}); !wrote) return std::unexpected(wrote.error().message());
        }
        // Without it nothing that was marked is found again, and no branch is begun: it is there before anybody uses it.
        if (const auto lasts = os::fs::sync(beside); !lasts) return std::unexpected(lasts.error().message());
        static_cast<void>(os::fs::rename(beside, file, false));
        if (const auto named = os::fs::sync(home.root); !named) return std::unexpected(named.error().message());
        std::filesystem::remove(beside, ignored);
    }
    return std::unexpected(std::format("{} cannot be made", file.string()));
}

}  // namespace luban

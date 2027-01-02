// luban.home.config: a file a person writes (TOML), read by whoever knows its words. A word is asked for by its name
// and its kind; one of another kind, and one nobody asked for, is a problem that says where it is, so that a word
// mistyped is not a word ignored. All of them are said at once.
export module luban.home.config;

import std;
import tomlplusplus;
import luban.home.terms;

export namespace luban {

// What a run is asked with is not looked through beyond this: whoever asks would hold up those who ask after them.
inline constexpr std::size_t kMostListed  = 1000;      // entries of one list
inline constexpr std::size_t kLongestText = 64 << 10;  // bytes of a definition or a description

class Written {
public:
    // The whole file; nothing in it where it does not read, and that is the problem. A list of more than `most` entries
    // is one too.
    explicit Written(std::string_view toml, std::size_t most = std::string_view::npos);
    Written(Written&&) noexcept            = default;
    Written& operator=(Written&&) noexcept = default;
    ~Written();

    bool                     has(std::string_view name) const;
    bool                     is(std::string_view name, std::string_view word);    // that word
    std::vector<std::string> names() const;    // all there are
    std::optional<std::string>               word(std::string_view name);     // never an empty one
    std::optional<std::vector<std::string>>  words(std::string_view name);
    std::optional<std::vector<std::string>>  words_or_word(std::string_view name);
    std::optional<bool>                      yes(std::string_view name);
    std::optional<std::uint64_t>             number(std::string_view name);
    std::optional<std::uint64_t>             bytes(std::string_view name);    // a number, or `512M`, `8G`
    std::optional<std::chrono::seconds>      time(std::string_view name);     // `90s`, `30m`, `2h`, `3d`
    // One of the words given, as its position among them.
    std::optional<std::size_t>               one_of(std::string_view name, std::span<const std::string_view> all);
    // Tables of this one; empty where they are not there. They are read before this one is.
    Written                                  table(std::string_view name);
    std::vector<Written>                     tables(std::string_view name);

    void say(std::string_view name, std::string what, std::string help = {});
    // Every problem of the file, once all that is known has been asked for; of the whole file's alone.
    Problems problems();

private:
    struct File;
    Written(std::shared_ptr<File> file, const toml::table* table, std::string where);
    const toml::node* node(std::string_view name);
    void              rest();
    bool              too_long(std::string_view name, const toml::array* list);

    std::shared_ptr<File>              file_;
    const toml::table*                 table_ { nullptr };
    std::string                        where_;
    std::set<std::string, std::less<>> known_;
};

// The same text with one word of its own said so, `value` as TOML writes it; all else of it stays as a person wrote it.
// Nothing where the text does not read, or has a table of that name.
std::optional<std::string> with_word(std::string_view toml, std::string_view name, std::string_view value);
// The same text without a word of its own, each line of it; nothing as well.
std::optional<std::string> without_word(std::string_view toml, std::string_view name);
// The same text without those words of a list for which `goes` holds: one that has a line to itself goes with that line.
std::optional<std::string> without_those(std::string_view toml, std::string_view list, const std::function<bool(std::string_view)>& goes);
// Words as TOML writes them.
std::string as_toml(std::string_view word);
std::string as_toml(std::span<const std::string> words);

std::optional<std::uint64_t>        read_bytes(std::string_view text);
std::optional<std::chrono::seconds> read_time(std::string_view text);

}  // namespace luban

module :private;

namespace luban {

namespace {

// A number and one letter after it.
std::optional<std::pair<std::uint64_t, char>> measured(std::string_view text) {
    std::uint64_t n = 0;
    const auto [end, wrong] = std::from_chars(text.data(), text.data() + text.size(), n);
    const auto rest = static_cast<std::size_t>(text.data() + text.size() - end);
    if (wrong != std::errc{} || rest > 1) return std::nullopt;
    return std::pair{n, rest == 0 ? '\0' : *end};
}

}  // namespace

std::optional<std::uint64_t> read_bytes(std::string_view text) {
    const auto m = measured(text);
    if (!m) return std::nullopt;
    constexpr std::string_view units = "KMGT";
    const auto unit = m->second == '\0' ? 0 : units.find(m->second) + 1;
    if (unit == units.npos + 1 || (unit != 0 && m->first > (~std::uint64_t{0} >> (10 * unit)))) return std::nullopt;
    return m->first << (10 * unit);
}

std::optional<std::chrono::seconds> read_time(std::string_view text) {
    const auto m = measured(text);
    if (!m || m->first > 1'000'000'000) return std::nullopt;
    const std::chrono::seconds::rep n = static_cast<std::chrono::seconds::rep>(m->first);
    switch (m->second) {
        case 's': return std::chrono::seconds{n};
        case 'm': return std::chrono::minutes{n};
        case 'h': return std::chrono::hours{n};
        case 'd': return std::chrono::days{n};
        default: return std::nullopt;
    }
}

struct Written::File {
    toml::table table;
    Problems    wrong;
    std::size_t most { std::string_view::npos };
};

Written::Written(std::string_view text, std::size_t most) : file_(std::make_shared<File>()) {
    file_->most = most;
    try {
        file_->table = toml::parse(text);
        table_       = &file_->table;
    } catch (const toml::parse_error& e) {
        file_->wrong.push_back({std::format("line {}", e.source().begin.line), std::string{e.description()}, {}});
    }
}

Written::Written(std::shared_ptr<File> file, const toml::table* table, std::string where)
    : file_(std::move(file)), table_(table), where_(std::move(where)) {}

Written::~Written() { rest(); }

const toml::node* Written::node(std::string_view name) {
    known_.emplace(name);
    return table_ ? table_->get(name) : nullptr;
}

bool Written::has(std::string_view name) const { return table_ && table_->contains(name); }

std::vector<std::string> Written::names() const {
    std::vector<std::string> out;
    if (table_)
        for (const auto& [key, _] : *table_) out.emplace_back(key.str());
    return out;
}

void Written::say(std::string_view name, std::string what, std::string help) {
    const auto* at = table_ ? table_->get(name) : nullptr;
    auto where = std::format("{}{}", where_, name);
    if (!at) at = table_;    // what is not there is missing in its table
    if (at && at->source().begin.line != 0) where += std::format(" (line {})", at->source().begin.line);
    file_->wrong.push_back({std::move(where), std::move(what), std::move(help)});
}

std::optional<std::string> Written::word(std::string_view name) {
    const auto* n = node(name);
    if (!n) return std::nullopt;
    if (auto value = n->value_exact<std::string>(); value && !value->empty()) return value;
    say(name, "is not a word");
    return std::nullopt;
}

std::optional<std::vector<std::string>> Written::words(std::string_view name) {
    const auto* n = node(name);
    if (!n) return std::nullopt;
    std::vector<std::string> out;
    const auto* list = n->as_array();
    if (too_long(name, list)) return std::nullopt;
    if (list)
        for (const auto& one : *list)
            if (auto value = one.value_exact<std::string>()) out.push_back(std::move(*value));
    if (list && out.size() == list->size()) return out;
    say(name, "is not a list of words");
    return std::nullopt;
}

std::optional<std::vector<std::string>> Written::words_or_word(std::string_view name) {
    const auto* n = node(name);
    if (!n || !n->is_string()) return words(name);
    return word(name).transform([](std::string one) { return std::vector{std::move(one)}; });
}

bool Written::is(std::string_view name, std::string_view word) {
    const auto* n = node(name);
    return n && n->value_exact<std::string>() == word;
}

std::optional<bool> Written::yes(std::string_view name) {
    const auto* n = node(name);
    if (!n) return std::nullopt;
    if (const auto value = n->value_exact<bool>()) return value;
    say(name, "is not true or false");
    return std::nullopt;
}

std::optional<std::uint64_t> Written::number(std::string_view name) {
    const auto* n = node(name);
    if (!n) return std::nullopt;
    if (const auto value = n->value_exact<std::int64_t>(); value && *value >= 0) return static_cast<std::uint64_t>(*value);
    say(name, "is not a number");
    return std::nullopt;
}

std::optional<std::uint64_t> Written::bytes(std::string_view name) {
    const auto* n = node(name);
    if (!n) return std::nullopt;
    if (const auto value = n->value_exact<std::int64_t>(); value && *value >= 0) return static_cast<std::uint64_t>(*value);
    if (const auto text = n->value_exact<std::string>())
        if (const auto value = read_bytes(*text)) return value;
    say(name, "is not a number of bytes, as in 512M or 8G");
    return std::nullopt;
}

std::optional<std::chrono::seconds> Written::time(std::string_view name) {
    const auto* n = node(name);
    if (!n) return std::nullopt;
    if (const auto text = n->value_exact<std::string>())
        if (const auto value = read_time(*text)) return value;
    say(name, "is not a time, as in 30m or 2h");
    return std::nullopt;
}

std::optional<std::size_t> Written::one_of(std::string_view name, std::span<const std::string_view> all) {
    const auto given = word(name);
    if (!given) return std::nullopt;
    if (const auto it = std::ranges::find(all, *given); it != all.end()) return static_cast<std::size_t>(it - all.begin());
    say(name, std::format("is `{}`", *given), all | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>());
    return std::nullopt;
}

Written Written::table(std::string_view name) {
    const auto* n = node(name);
    const auto* t = n ? n->as_table() : nullptr;
    if (n && !t) say(name, "is not a table");
    return {file_, t, std::format("{}{}.", where_, name)};
}

std::vector<Written> Written::tables(std::string_view name) {
    std::vector<Written> out;
    const auto* n = node(name);
    if (!n) return out;
    const auto* list = n->as_array();
    if (too_long(name, list)) return out;
    if (list && std::ranges::all_of(*list, [](const auto& one) { return one.is_table(); }))
        for (std::size_t i = 0; i < list->size(); ++i)
            out.push_back(Written{file_, list->get(i)->as_table(), std::format("{}{}[{}].", where_, name, i + 1)});
    else
        say(name, "is not a list of tables");
    return out;
}

bool Written::too_long(std::string_view name, const toml::array* list) {
    if (!list || list->size() <= file_->most) return false;
    say(name, std::format("lists {} entries: at most {} are taken", list->size(), file_->most));
    return true;
}

void Written::rest() {
    if (!file_ || !table_) return;
    for (const auto& [key, _] : *std::exchange(table_, nullptr))
        if (!known_.contains(std::string_view{key.str()})) {
            const auto at = key.source().begin.line;
            file_->wrong.push_back({std::format("{}{} (line {})", where_, key.str(), at), "is not known here",
                                    known_ | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>()});
        }
}

std::string as_toml(std::string_view word) {
    std::string out {'"'};
    for (const char c : word) {
        if (c == '"' || c == '\\') (out += '\\') += c;
        else if (c == '\n') out += "\\n";
        else if (static_cast<unsigned char>(c) < 0x20) out += std::format("\\u{:04x}", static_cast<unsigned>(c));
        else out += c;
    }
    return out + '"';
}

std::string as_toml(std::span<const std::string> words) {
    return std::format("[{}]", words | std::views::transform([](const std::string& w) { return as_toml(std::string_view{w}); })
                                   | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>());
}

namespace {

// Where in a text the places in its source are: each looked for from the one before it, where that comes earlier.
struct Places {
    std::string_view text;
    std::size_t      line_from { 0 };    // where the line of the last one begins

    std::size_t operator()(const toml::source_position& to) {
        if (to.line < line_ || (to.line == line_ && to.column < column_)) *this = {text};
        for (; line_ < to.line; ++line_, column_ = 1) at_ = line_from = text.find('\n', at_) + 1;
        // A column counts characters, and one may be several bytes.
        for (; column_ < to.column && at_ < text.size(); ++column_)
            do ++at_; while (at_ < text.size() && (static_cast<unsigned char>(text[at_]) & 0xc0) == 0x80);
        return at_;
    }

    std::uint32_t line_ { 1 }, column_ { 1 };
    std::size_t   at_ { 0 };
};
std::size_t place_in(std::string_view text, const toml::source_position& at) { return Places{text}(at); }

// Whether it lies beside its name. A table by its heading, or by names with a dot, lies in as many places as were written.
bool beside_its_name(const toml::node& one) {
    if (const auto* table = one.as_table()) return table->is_inline();
    const auto* list = one.as_array();
    return !list || !list->is_array_of_tables();
}

}  // namespace

std::optional<std::string> without_word(std::string_view toml, std::string_view name) {
    std::string text {toml};
    try {
        const auto table = toml::parse(toml);
        for (const auto& [key, one] : table) {
            if (key.str() != name) continue;
            if (!beside_its_name(one)) return std::nullopt;
            const auto from = place_in(text, key.source().begin), to = text.find('\n', place_in(text, one.source().end));
            return text.erase(from, to == text.npos ? to : to + 1 - from);
        }
        return text;
    } catch (const toml::parse_error&) {
        return std::nullopt;
    }
}

std::optional<std::string> without_those(std::string_view toml, std::string_view list, const std::function<bool(std::string_view)>& goes) {
    std::string text {toml};
    const auto  past_blanks = [&](std::size_t at) { return std::min(text.find_first_not_of(" \t\r", at), text.size()); };
    // The comma after one, which may stand lines further on, behind what is said of it.
    const auto  comma_after = [&](std::size_t at) {
        while ((at = text.find_first_not_of(" \t\r\n", at)) != text.npos && text[at] == '#') at = std::min(text.find('\n', at), text.size());
        return at != text.npos && text[at] == ',' ? at : text.npos;
    };
    try {
        const auto  table = toml::parse(toml);
        const auto* all   = table[list].as_array();
        if (!all) return text;
        struct One { std::size_t from, line, to; };    // its line, and where it ends
        std::vector<One> those;
        Places           place {toml};
        for (const auto& each : *all)
            if (const auto* word = each.as_string(); word && goes(word->get())) {
                const auto from = place(word->source().begin), line = place.line_from;
                those.push_back({from, line, place(word->source().end)});
            }
        // From the last on, so that the places of those before it stay what they are.
        for (auto [from, line, to] : those | std::views::reverse) {
            const auto comma = comma_after(to);
            to = past_blanks(to);
            if (comma == to) to = past_blanks(to + 1);
            else if (comma != text.npos) text.erase(comma, 1);    // and what lies between stays
            if (past_blanks(line) == from && (to == text.size() || text[to] == '\n' || text[to] == '#')) {
                from = line;
                to   = std::min(text.find('\n', to), text.size() - 1) + 1;
            } else if (const auto before = text.find_last_not_of(" \t", from - 1); comma == text.npos && text[before] == ',') {
                from = before;
            }
            text.erase(from, to - from);
        }
        return text;
    } catch (const toml::parse_error&) {
        return std::nullopt;
    }
}

std::optional<std::string> with_word(std::string_view toml, std::string_view name, std::string_view value) {
    std::string text {toml};
    const auto  place = [&](const toml::source_position& at) { return place_in(text, at); };
    try {
        const auto table = toml::parse(toml);
        if (const auto* node = table.get(name)) {
            if (!beside_its_name(*node)) return std::nullopt;
            const auto from = place(node->source().begin), to = place(node->source().end);
            return text.replace(from, to - from, value);
        }
        // Before the first table, where the words of the whole file are.
        std::size_t at = 0;
        for (const auto& [key, one] : table)
            if (one.is_value() || (one.is_array() && !one.as_array()->is_array_of_tables())) at = std::max(at, place(one.source().end));
        if (at != 0) at = std::min(text.find('\n', at), text.size());
        // A name with a dot in it is one word, and a dot would make it a table.
        const bool bare = std::ranges::all_of(name, [](unsigned char c) { return (c < 0x80 && std::isalnum(c) != 0) || c == '-' || c == '_'; });
        const auto line = std::format("{} = {}", bare ? std::string{name} : as_toml(name), value);
        return at == 0 ? std::format("{}\n{}", line, text) : text.insert(at, "\n" + line);
    } catch (const toml::parse_error&) {
        return std::nullopt;
    }
}

Problems Written::problems() {
    rest();
    return std::move(file_->wrong);
}

}  // namespace luban

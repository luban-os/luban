// luban.run.written: a file a person writes (TOML), read by whoever knows its words. A word is asked for by its name
// and its kind; one of another kind, and one nobody asked for, is a problem that says where it is, so that a word
// mistyped is not a word ignored. All of them are said at once.
export module luban.run.written;

import std;
import tomlplusplus;
import luban.run.record;

export namespace luban::run {

class Written {
public:
    // The whole file; nothing in it where it does not read, and that is the problem.
    explicit Written(std::string_view toml);
    Written(Written&&) noexcept            = default;
    Written& operator=(Written&&) noexcept = default;
    ~Written();

    bool                     has(std::string_view name) const;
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

    std::shared_ptr<File>              file_;
    const toml::table*                 table_ { nullptr };
    std::string                        where_;
    std::set<std::string, std::less<>> known_;
};

std::optional<std::uint64_t>        read_bytes(std::string_view text);
std::optional<std::chrono::seconds> read_time(std::string_view text);

}  // namespace luban::run

module :private;

namespace luban::run {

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
};

Written::Written(std::string_view text) : file_(std::make_shared<File>()) {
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
    if (list && std::ranges::all_of(*list, [](const auto& one) { return one.is_table(); }))
        for (std::size_t i = 0; i < list->size(); ++i)
            out.push_back(Written{file_, list->get(i)->as_table(), std::format("{}{}[{}].", where_, name, i + 1)});
    else
        say(name, "is not a list of tables");
    return out;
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

Problems Written::problems() {
    rest();
    return std::move(file_->wrong);
}

}  // namespace luban::run

// luban.run.table: every run there is, in files. One program writes them, the manager; each is whole at every
// moment, so that the manager may end at any point and the next one goes on from there. How a run's program ended
// is written by its supervisor, in a file of the run's own, and needs no manager. No program outlasts the loss of
// power, so a record is not waited for until it is on the disk; one that has ended is, and one of which somebody is
// told that it goes on. `loose` names the others, which the manager sees to.
export module luban.run.table;

import std;
export import luban.home;
export import luban.run.record;

export namespace luban {

struct Ended {
    Ending       ending;            // of the run's program
    std::int64_t over { 0 };
    bool         left { false };    // others it started go on, in the manager's hand
    std::uint64_t term { 1 };       // whose program it was
};
std::expected<void, std::string> write_ending(const Home& home, RunId id, const Ended& ended);
std::optional<Ended>             read_ending(const Home& home, RunId id);

class Table {
public:
    // Reads what there is. A record that does not read is left where it is and named in `unread`.
    static std::expected<Table, std::string> open(Home home);

    // The next number, which no other run ever has: written down before it is given. Its directory holds it from then on; where the power goes in
    // that moment nobody was told of it.
    std::expected<RunId, std::string> take();
    RunId                             next() const { return last_ + 1; }    // what `take` would give now
    // Makes the directory of a run whose number was taken for it, and writes it.
    std::expected<void, std::string> add(Record record);
    // Changes one with `change` and writes it.
    std::expected<void, std::string> change(RunId id, const std::function<void(Record&)>& change);
    // The records that were written since this was asked last and may not be on the disk: what a run changed is found by its record.
    std::vector<std::filesystem::path> loose() { return std::exchange(loose_, {}) | std::views::filter([&](RunId id) { return runs_.contains(id); }) | std::views::transform([&](RunId id) { return home_.record(id); }) | std::ranges::to<std::vector>(); }
    // Removes one that has ended, with its directory.
    void forget(RunId id);

    const Record*                   find(RunId id) const;
    const std::map<RunId, Record>&  all() const { return runs_; }
    // `id` and every run asked for beneath it, each before those it asked for.
    std::vector<RunId>              family(RunId id) const;
    const std::vector<std::string>& unread() const { return unread_; }
    // How many changes there were since this was opened; whether a run changed after so many, and which were forgotten since.
    std::uint64_t                   changes() const { return changes_; }
    bool                            changed_since(RunId id, std::uint64_t changes) const;
    std::vector<RunId>              forgotten_since(std::uint64_t changes) const;

private:
    explicit Table(Home home) : home_(std::move(home)) {}
    Home                     home_;
    std::map<RunId, Record>  runs_;
    std::vector<std::string> unread_;
    RunId                    last_ { 0 };
    std::set<RunId>                loose_;
    std::uint64_t                  changes_ { 0 };
    std::map<RunId, std::uint64_t> changed_;      // of those that changed at all, when they did last
    std::map<std::uint64_t, RunId> forgotten_;
};

}  // namespace luban

module :private;

namespace luban {

namespace {

namespace fs = std::filesystem;

std::optional<RunId> number(std::string_view text) {
    RunId id = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), id);
    if (error != std::errc{} || end != text.data() + text.size() || id == 0) return std::nullopt;
    return id;
}

std::optional<Json> parsed(const std::string& text) {
    auto json = read_json(text);
    if (json.is_discarded()) return std::nullopt;
    return json;
}

}  // namespace

std::expected<void, std::string> write_ending(const Home& home, RunId id, const Ended& ended) {
    Record as;
    as.id     = id;
    as.ending = ended.ending;
    Json text = to_json(as)["ending"];
    text["over"] = ended.over;
    text["left"] = ended.left;
    text["term"] = ended.term;
    return write_passing(home.ending(id), text.dump(-1, ' ', false, Json::error_handler_t::replace));
}

std::optional<Ended> read_ending(const Home& home, RunId id) {
    const auto text = read_file(home.ending(id));
    if (!text || !*text) return std::nullopt;
    const auto json = parsed(**text);
    if (!json) return std::nullopt;
    const auto record = read_record({{"run", id}, {"ending", *json}, {"over", json->value("over", std::int64_t{0})}});
    if (!record || !record->ending) return std::nullopt;
    return Ended{*record->ending, record->over, json->value("left", false), json->value("term", std::uint64_t{1})};
}

std::expected<Table, std::string> Table::open(Home home) {
    Table table {std::move(home)};
    std::error_code ec;
    fs::create_directories(table.home_.runs(), ec);
    if (ec) return std::unexpected(std::format("{} cannot be made: {}", table.home_.runs().string(), ec.message()));
    if (const auto last = read_file(table.home_.runs() / "last"); last && *last) table.last_ = number(**last).value_or(0);
    for (fs::directory_iterator it {table.home_.runs(), ec}, end; !ec && it != end; it.increment(ec)) {
        const auto id = number(it->path().filename().string());
        if (!id) continue;
        table.last_ = std::max(table.last_, *id);
        const auto text = read_file(table.home_.record(*id));
        // A directory without a record is one of a run that was never written down: nothing was started.
        if (text && !*text) { fs::remove_all(it->path(), ec); ec.clear(); continue; }
        const auto json   = text ? parsed(**text) : std::nullopt;
        auto       record = json ? read_record(*json) : std::unexpected(std::string{"it is not JSON"});
        if (record && record->id == *id) table.runs_.emplace(*id, std::move(*record));
        else table.unread_.push_back(table.home_.record(*id).string());
    }
    if (ec) return std::unexpected(std::format("{} cannot be read: {}", table.home_.runs().string(), ec.message()));
    return table;
}

std::expected<RunId, std::string> Table::take() {
    if (const auto w = write_passing(home_.runs() / "last", std::to_string(last_ + 1)); !w) return std::unexpected(w.error());
    return ++last_;
}

std::expected<void, std::string> Table::add(Record record) {
    std::error_code ec;
    fs::create_directories(home_.door(record.id), ec);
    if (ec) return std::unexpected(std::format("{} cannot be made: {}", home_.door(record.id).string(), ec.message()));
    if (const auto w = write_passing(home_.record(record.id), to_json(record).dump(1, ' ', false, Json::error_handler_t::replace)); !w) return std::unexpected(w.error());
    loose_.insert(record.id);
    changed_[record.id] = ++changes_;
    runs_.emplace(record.id, std::move(record));
    return {};
}

std::expected<void, std::string> Table::change(RunId id, const std::function<void(Record&)>& change) {
    const auto it = runs_.find(id);
    if (it == runs_.end()) return std::unexpected(std::format("there is no run {}", id));
    change(it->second);
    changed_[id] = ++changes_;
    const auto text = to_json(it->second).dump(1, ' ', false, Json::error_handler_t::replace);
    // One that is on the disk is not replaced by what may not be: after a loss of power that could be neither.
    if (it->second.active() && loose_.contains(id)) return write_passing(home_.record(id), text);
    loose_.erase(id);
    return write_file(home_.record(id), text);
}

void Table::forget(RunId id) {
    runs_.erase(id);
    changed_.erase(id);
    forgotten_.emplace(++changes_, id);
    std::error_code ignored;
    fs::remove_all(home_.run(id), ignored);
}

bool Table::changed_since(RunId id, std::uint64_t changes) const {
    const auto it = changed_.find(id);
    return it != changed_.end() && it->second > changes;
}

std::vector<RunId> Table::forgotten_since(std::uint64_t changes) const {
    return std::ranges::subrange(forgotten_.upper_bound(changes), forgotten_.end()) | std::views::values | std::ranges::to<std::vector>();
}

const Record* Table::find(RunId id) const {
    const auto it = runs_.find(id);
    return it == runs_.end() ? nullptr : &it->second;
}

std::vector<RunId> Table::family(RunId id) const {
    std::vector<RunId> out {id};
    // A run is asked for by one with a smaller number.
    for (const auto& [other, record] : runs_)
        if (record.parent && std::ranges::contains(out, *record.parent)) out.push_back(other);
    return out;
}

}  // namespace luban

// luban.run.shown: what a run has, in rows for a person: all that its environment gives it and all that was given to it,
// and where the definition of the environment came from. Whoever says yes to a run reads it here.
export module luban.run.shown;

import std;
export import nlohmann.json;
export import luban.run.record;

export namespace luban {

std::string bytes(std::uint64_t n);
// What a program is started through: its own runner first.
std::string by_names(std::span<const Through> through);

// `told` is the record as it was told (luban.provision.explained), with what decided each part.
std::vector<std::vector<std::string>> shown_rows(const Record& record, const nlohmann::json& told);
// Of a run that moves between nodes of its owner: where it goes on, and where it came from.
std::vector<std::vector<std::string>> nodes_of_it(const Record& record);

}  // namespace luban

module :private;

namespace luban {

namespace {

using Rows = std::vector<std::vector<std::string>>;

// Where a place comes from, for a person.
std::string from_where(const subos::Place& p) {
    const auto rest = p.from.substr(p.from.find(':') + 1);
    if (p.from.starts_with("xfs:")) return "a branch of it";
    if (p.from.starts_with("own:")) return "the run's own";
    if (p.from.starts_with("apart:")) return "what is written goes with the run";
    if (p.from.starts_with("empty:")) return "nothing is in it";
    if (p.from.starts_with("luban:")) return "the way to luban";
    return rest == p.at ? "" : rest;
}

std::string listed(std::span<const std::string> words) { return words | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>(); }

// Each of several under one head.
void add(Rows& rows, std::string_view head, std::span<const std::string> each) {
    for (const auto& one : each) rows.push_back({std::string{std::exchange(head, "")}, one});
}

// A system is one thing for a person, whatever it is made of; with it is where it holds what it is written to.
std::vector<std::string> places_of(const subos::Environment& e, int generation) {
    std::vector<std::string> out;
    const auto system = system_in(e);
    if (!system.empty()) out.push_back(std::format("the system {}{}, {}", system, generation ? std::format(", generation {} of its packages", generation) : "", e.changes == subos::Changes::keep ? "read and written" : "what is written goes with the run"));
    for (const auto& p : e.places) {
        if (!system.empty() && (p.from.starts_with(kOfSystem) || p.from.starts_with("empty:") || p.from.starts_with("luban:") || p.at.starts_with("/run/luban"))) continue;
        const auto from = from_where(p);
        out.push_back(std::format("{}  {}{}", p.at, p.write ? "read and written" : "read", from.empty() ? "" : ": " + from));
        if (!p.hidden.empty()) out.back() += std::format("; without {}", listed(p.hidden));
        if (!p.read_only.empty()) out.back() += std::format("; only read: {}", listed(p.read_only));
    }
    return out;
}

// How far a machine's clock is apart, in the largest unit that says it whole.
std::string clock_of(std::int64_t ahead) {
    constexpr std::pair<std::int64_t, std::string_view> kUnits[] = {{86400, "days"}, {3600, "hours"}, {60, "minutes"}, {1, "seconds"}};
    const auto& [unit, name] = *std::ranges::find_if(kUnits, [&](const auto& u) { return ahead % u.first == 0; });
    return std::format("{} {} {} this computer's", std::abs(ahead / unit), name, ahead > 0 ? "ahead of" : "behind");
}

// What the environment gives.
// `none`; or which kinds are let, which are asked for, and which are refused.
std::string of_the_host(const Host_may& may) {
    std::vector<std::string> let, asked, not_let;
    for (std::size_t i = 0; i < kOfHost.size(); ++i) {
        const auto& one = may.kinds[i];
        if (!one.only.empty()) let.push_back(std::format("{}: {}", kOfHost[i], in_words(one)));
        else (one.lets == Lets::yes ? let : one.lets == Lets::ask ? asked : not_let).emplace_back(kOfHost[i]);
    }
    std::string out;
    for (const auto& [what, all] : {std::pair{"let ", &let}, {"asked for ", &asked}, {"refused ", &not_let}})
        if (!all->empty()) out += std::format("{}{}{}", out.empty() ? "" : "; ", what, listed(*all));
    return std::format("{}  ({})", let.empty() && asked.empty() ? "nothing" : out, may.by.empty() ? "the default" : may.by);
}

void of_environment(Rows& rows, const Record& record, const std::function<std::string(const char*)>& by) {
    const auto& e = record.environment;
    if (e.kernel != subos::Kernel::outer) rows.push_back({"kernel", std::format("a Linux of its own{}{}", record.root ? ", whose root it is" : "", record.disk ? ", with all its files on a disk that others who work there share" : "")});
    if (record.ahead) rows.push_back({"clock", clock_of(record.ahead)});
    if (e.limits.memory_bytes) rows.push_back({"memory", std::format("{}  ({})", bytes(*e.limits.memory_bytes), by("memory"))});
    if (e.limits.processors) rows.push_back({"processors", std::to_string(*e.limits.processors)});
    if (e.limits.time) rows.push_back({"time", std::format("{} s  ({})", e.limits.time->count(), by("time"))});
    const auto places = places_of(e, record.generation);
    add(rows, "finds", places);
    rows.push_back({places.empty() ? "finds" : "", e.finds == subos::Finds::all ? places.empty() ? "all its owner finds: nothing holds it" : "and all else its owner finds: nothing holds it"
                         : std::string{places.empty() ? "nothing" : "nothing else"} + (record.boundary == subos::Isolation::agreed ? ", by agreement: nothing holds it to that" : "")});
    rows.push_back({"network", e.network == subos::Network::none ? "none" : !record.proxy.empty() ? std::format("{}, through {} alone", e.hosts == std::vector<std::string>{"*"} ? "every host" : listed(e.hosts), record.proxy)
                               : e.network == subos::Network::named ? listed(e.hosts)
                               : asks_for_hosts(e) ? "every host, and nothing that listens on this computer" : "all of it"});
    if (record.linked) rows.push_back({"link", record.linked->link.empty() ? std::string{"none now, as a computer whose cable is out"}
                                                                            : std::format("{}: the others there find it as {}{}", record.linked->link, record.linked->as, record.linked->address.empty() ? "" : " and " + record.linked->address)});
    if (e.finds == subos::Finds::given) rows.push_back({"of the host", of_the_host(record.host)});
    if (!e.devices.empty()) rows.push_back({"devices", listed(e.devices)});
    if (!e.tools.empty()) rows.push_back({"tools", listed(e.tools) + (record.tools.empty() ? "" : std::format("  (in {})", record.tools))});
    rows.push_back({"changes", e.changes == subos::Changes::keep ? "take effect at once"
                               : e.changes == subos::Changes::branch ? "wait for a word" : "are thrown away"});
    rows.push_back({"stays", e.life == subos::Life::run ? "for the run" : e.life == subos::Life::task ? "for the task" : "as long as its agent"});
}

}  // namespace

std::string bytes(std::uint64_t n) {
    constexpr std::string_view unit = "BKMGT";
    double value = static_cast<double>(n);
    std::size_t i = 0;
    for (; value >= 1000 && i + 1 < unit.size(); ++i) value /= 1024;
    return i == 0 ? std::format("{}B", n) : value < 10 ? std::format("{:.1f}{}", value, unit[i]) : std::format("{:.0f}{}", value, unit[i]);
}

std::string by_names(std::span<const Through> through) {
    return through | std::views::transform([](const Through& t) { return std::format("{}  ({})", t.name, t.command | std::views::join_with(' ') | std::ranges::to<std::string>()); })
         | std::views::join_with(std::string_view{", then "}) | std::ranges::to<std::string>();
}

std::vector<std::vector<std::string>> nodes_of_it(const Record& record) {
    std::vector<std::vector<std::string>> rows;
    const auto as = [](const Moved& m, std::string_view more) { return std::format("{}, as run {} there{}", m.called.empty() ? m.node.substr(0, 12) : m.called, m.run, more); };
    if (record.away) rows.push_back({"goes on at", record.away->settled ? as(*record.away, "") : std::format("{} soon: it is on its way", record.away->called)});
    if (record.came) rows.push_back({"came from", as(*record.came, record.came->settled ? "" : "; that it goes on here is still to be said there")});
    return rows;
}

std::vector<std::vector<std::string>> shown_rows(const Record& record, const nlohmann::json& told) {
    const std::function<std::string(const char*)> by = [&](const char* word) {
        return told.contains("by") ? told["by"].value(word, std::string{"the run it is asked for in"}) : std::string{};
    };
    const auto defined = told.value("defined", std::string{});
    Rows rows {{"program", record.path}};
    if (!record.through.empty()) rows.push_back({"through", by_names(record.through)});
    // Which words it is given beside its own once it has slept.
    if (record.again.size() > 1 && record.again != record.arguments) rows.push_back({"goes on with", listed(std::span{record.again}.subspan(1))});
    rows.append_range(nodes_of_it(record));
    if (!record.work.empty()) rows.push_back({"starts in", record.work});
    rows.push_back({"in", std::format("{}  ({}){}", record.environment.name, by("in"), defined.empty() ? "" : ", defined by " + defined)});
    if (record.shares) rows.push_back({"", std::format("the environment of run {}", *record.shares)});
    if (record.beside) rows.push_back({"beside", std::format("run {}, {}", *record.beside, record.on_the_host ? "for which it is done on the host and with which it ends" : "and not within what that may")});
    if (!record.visits.empty()) rows.push_back({"asked from", std::format("{}, another node of its owner", record.visits)});
    rows.push_back({"files", std::format("{}  ({})", record.files, by("files"))});
    add(rows, "marks for secrets in", record.hide_secrets_in);
    if (told.contains("by") && told["by"].contains("as")) rows.push_back({"as", std::format("{}  ({})", told.value("as", std::string{}), by("as"))});
    else rows.push_back({"agent", std::format("{}  ({})", record.agent ? "a new one" : "no", by("agent"))});
    if (record.flow) {
        rows.push_back({"action flow", record.flow->name});
        if (record.flow->may.empty()) rows.push_back({"does at most", "nothing: it only reads"});
        else add(rows, "does at most", record.flow->may);
    }
    add(rows, "may", record.may);
    if (record.outside) rows.push_back({"has read", "what came from outside of this system: more is asked for"});
    of_environment(rows, record, by);
    add(rows, "home begins with", record.copies);
    if (!record.keys.empty()) rows.push_back({"variables", std::format("{}: passed although they hold a key", listed(record.keys))});
    return rows;
}

}  // namespace luban

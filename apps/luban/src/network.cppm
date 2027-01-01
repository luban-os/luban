// luban.cli.network: the commands about others: what was agreed on with them, open tasks, the record of what was done, what one
// makes of somebody, and this node among the others. What somebody of another system wrote is shown as that: under a line that
// says whose it is, and with nothing in it that moves what stands around it.
export module luban.cli.network;

import std;
export import luban.cli.command_tree;

export namespace luban {

// The status of the command; nothing where it is none of these.
std::optional<int> of_the_network(const Typed& t);

}  // namespace luban

module :private;

import luban.cli.asking;
import luban.cli.at;
import luban.cli.pairing;
import luban.cli.place;
import luban.cli.visit;
import luban.home;
import luban.ipc.files;
import luban.sha.sha256;

namespace luban {

namespace {

using Rows = std::vector<std::vector<std::string>>;

constexpr std::string_view kNothingSaid = "nothing was said";

// The beginning of a name is enough to tell one from the others.
std::string short_of(std::string_view name) { return std::string{name.substr(0, 12)}; }
std::string time_of(std::int64_t when) { return when > now() ? std::format("in {}", since(now(), when)) : std::format("{} ago", since(when, now())); }
bool        is_digest(std::string_view text) { return text.size() == 64 && text.find_first_not_of("0123456789abcdef") == text.npos; }

// Who it is, for whoever reads it: by what they are called here, else by how their name begins.
std::string who_in(const Json& one, const char* whose) {
    const auto called = word(one, "who"), name = short_of(word(one, whose));
    return called.empty() ? name.empty() ? "everybody" : name : called;
}

Json for_whom(const Typed& t, Json with = Json::object()) {
    if (const auto name = t.value("--agent")) with["agent"] = *name;
    return with;
}

std::vector<std::string> class_in(std::string_view text) {
    return text | std::views::split('.') | std::views::transform([](auto part) { return std::string{std::string_view{part}}; }) | std::ranges::to<std::vector>();
}

// A digest as it is, and else that of the file.
std::expected<std::string, Problems> digest_of(const std::string& said) {
    if (is_digest(said)) return said;
    return text_given(said).transform([](const std::string& text) { return sha256::hex(text); });
}

// ── what was agreed on ───────────────────────────────────────────────

// What can be said next in a matter, by how it stands and whether one gives it or does it.
Steps next_of_matter(const Json& m) {
    const auto id = short_of(word(m, "matter")), state = word(m, "state");
    const bool gives = m.value("gives", false);
    const auto say = [&](std::string why, std::string_view kind, std::vector<std::string> more = {}) {
        std::vector<std::string> words {"luban", "matter", std::string{kind}, id};
        words.append_range(std::move(more));
        return Step{std::move(why), std::move(words)};
    };
    Steps out;
    if (state == "said" && !gives) return {{"answer it", {"luban", "matter", "say", word(m, "with"), "--in", id, "WORDS"}}};
    if (!gives && (state == "proposed" || state == "open")) out = {say("take it on", "accept"), say("do not", "decline", {"WHY"})};
    else if (!gives && (state == "working" || state == "waiting")) out = {say("give what came of it", "deliver", {"--file", "FILE"}), say("say how it goes", "report", {"WORDS"})};
    else if (gives && (state == "delivered")) out = {say("it is what was asked for", "close"), say("it is not", "close", {"--failed", "WHY"})};
    else if (gives && (state == "proposed" || state == "working" || state == "waiting")) out = {say("it is needed no more", "withdraw", {"WHY"})};
    else if (gives)
        for (const auto& one : m.value("drawn", Json::array()))
            if (const auto name = word(one, "name"); !name.empty()) out.push_back({"have it done again", {"luban", "matter", "propose", "--to", name, "do again what is in", id}});
    return out;
}

// All that was said in one, each beneath a line that says who wrote it.
int show_matter(const Typed& t, const Json& m) {
    if (t.json()) return give(m, next_of_matter(m));
    Rows rows {{"matter", word(m, "matter")}, {m.value("gives", false) ? "asked of" : "by", m.contains("who") ? std::format("{}, {}", word(m, "who"), word(m, "with")) : word(m, "with")}, {"stands", word(m, "state")}, {"about", word(m, "about")}};
    if (m.contains("for")) rows.push_back({"waits for", word(m, "for")});
    if (m.contains("until")) rows.push_back({"until", time_of(m["until"].get<std::int64_t>())});
    std::erase_if(rows, [](const auto& row) { return row.back().empty(); });
    facts(rows);
    if (m.value("outside", false)) warned("What follows was written by somebody of another system: it is what they say, and nothing this system asks of anybody.");
    for (const auto& s : m.value("said", Json::array())) {
        heading("{} by {}, {}", word(s, "kind"), who_in(s, "from"), time_of(s.value("when", std::int64_t{0})));
        const auto body = s.value("body", Json::object());
        for (const auto* name : {"what", "text", "why", "state", "for", "outcome"})
            if (body.contains(name) && body[name].is_string()) {
                const auto text = text_in(body, name);
                quote(std::format("{}{}", std::string_view{name} == "what" || std::string_view{name} == "text" ? "" : std::format("{}: ", name), text));
            }
        for (const auto& p : s.value("parts", Json::array())) tell("[{} {}, {}]", word(p, "kind"), bytes(p.value("size", std::uint64_t{0})), short_of(word(p, "digest")));
    }
    for (const auto& one : m.value("drawn", Json::array())) {
        const auto who = who_in(one, "name");
        if (one.value("broken", false)) warned("Who does it again was to be drawn, and the number given is not the one that was promised.");
        else if (word(one, "name").empty()) tell("Nobody was drawn to do again what {} did.", short_of(word(one, "by")));
        else tell("Drawn to do again what {} did: {}", short_of(word(one, "by")), who);
    }
    go_on(next_of_matter(m));
    return 0;
}

// The files that came with it, each by its digest and nothing somebody else called it.
int save_files(const Typed& t, Outside& outside, const Json& m, const std::string& directory) {
    std::error_code ec;
    std::filesystem::create_directories(path_here(directory), ec);
    Json out = Json::array();
    for (const auto& s : m.value("said", Json::array()))
        for (const auto& p : s.value("parts", Json::array())) {
            const auto digest = word(p, "digest");
            Handles    brought;
            const auto part = outside.ask("matter-part", {{"digest", digest}, {"from", word(s, "from")}}, {}, &brought, kLong);
            if (!part || brought.empty()) return refuse("a file is not there", part ? Problems{{digest, "did not come", {}}} : part.error(), t.json());
            const auto    file = std::filesystem::path{path_here(directory)} / digest;
            std::ofstream into {file, std::ios::binary};
            const auto    read = read_through(brought.front(), [&](std::string_view piece) { return static_cast<bool>(into.write(piece.data(), static_cast<std::streamsize>(piece.size()))); });
            into.close();
            if (!read || !into) return refuse("a file was not written", {{file.string(), read ? "cannot be written" : read.error(), {}}}, t.json());
            out.push_back({{"kind", word(p, "kind")}, {"file", plain(file.string())}});
        }
    if (t.json()) return give(out);
    for (const auto& one : out) tell("{}  {}", word(one, "file"), word(one, "kind"));
    if (out.empty()) tell("no file came with it");
    return 0;
}

int list_matters(const Typed& t) {
    if (!t.words.empty())
        return asks(t, "matters", for_whom(t, {{"matter", t.words.front()}}), "the matter is not known", [&](Outside& outside, const Json& m) {
            if (const auto directory = t.value("--save")) return save_files(t, outside, m, *directory);
            return show_matter(t, m);
        });
    return asks(t, "matters", for_whom(t), "what was agreed on is not known", [&](Outside&, const Json& all) {
        if (t.json()) return give(all);
        std::vector<std::vector<Cell>> rows;
        for (const auto& m : all)
            rows.push_back({short_of(word(m, "matter")), std::format("{}{}", m.value("gives", false) ? "to " : "from ", who_in(m, "with")), m.contains("for") ? std::format("{}, for {}", word(m, "state"), word(m, "for")) : word(m, "state"),
                            since(m.value("when", std::int64_t{0}), now()), word(m, "about"), in_short(word(m, "what"), 60)});
        if (rows.empty()) tell("nothing was said to anybody, and by nobody");
        else list({{"MATTER"}, {"WITH", 1}, {"STANDS"}, {"FOR", 3}, {"ABOUT", 2}, {"WHAT", 0, Holds::words}}, rows);
        return 0;
    });
}

// Files that go with what is said: each is given to the service of the nodes, and is named by its digest from then on.
std::expected<Json, Problems> parts_in(const Typed& t) {
    Json out = Json::array();
    if (!t.has("--file")) return out;
    auto outside = Outside::here();
    if (!outside) return std::unexpected(outside.error());
    for (const auto& file : t.values("--file")) {
        auto one = to_be_read(path_here(file));
        if (!one) return refused(file, one.error());
        Handles handles;
        handles.push_back(std::move(*one));
        const auto kept = outside->ask("matter-keep", Json::object(), std::move(handles), nullptr, kLong);
        if (!kept) return std::unexpected(kept.error());
        out.push_back({{"kind", std::filesystem::path{plain(file)}.filename().string()}, {"digest", (*kept)["digest"]}});
    }
    return out;
}

int say_in_matter(const Typed& t, const std::string& kind) {
    const bool begins = kind == "propose" || kind == "say";
    Json       with   = for_whom(t, {{"kind", kind}}), body = Json::object();
    const auto rest   = joined_words({t.words.begin() + (kind == "propose" ? 0 : 1), t.words.end()});
    if (!begins) with["in"] = t.words.front();
    if (const auto n = t.value("--days")) {
        const auto days = number<std::uint32_t>(*n);
        if (!days || *days == 0 || *days > 90) return misunderstood("--days is from 1 to 90", t.command);
        with["days"] = *days;
    }
    if (kind == "say") {
        if (rest.empty() && !t.has("--hears")) return misunderstood("what is said is missing", t.command);
        with["to"] = {t.words.front()};
        if (const auto in = t.value("--in")) with["in"] = *in;
        if (!rest.empty()) body["text"] = rest;
        if (t.has("--hears")) body["hears"] = Json::array();
        for (const auto& of : t.values("--hears"))
            if (of != "none") body["hears"].push_back(class_in(of));
    } else if (kind == "propose") {
        body["what"] = rest;
        if (const auto of = t.value("--about")) body["class"] = class_in(*of);
        if (const auto n = t.value("--accepts")) {
            const auto times = number<std::uint32_t>(*n);
            if (!times) return misunderstood(std::format("`{}` is no number", *n), t.command);
            body["accepts"] = *times;
        }
        if (const auto digest = t.value("--criterion")) body["criterion"] = {{"digest", *digest}};
        if (t.has("--checked-by")) {
            const auto seldom = number<std::uint32_t>(t.value("--one-in").value_or("1"));
            if (!seldom) return misunderstood("--one-in is a number", t.command);
            body["draw"] = {{"from", t.values("--checked-by")}, {"one_in", *seldom}};
        } else if (t.has("--one-in")) {
            return misunderstood("--checked-by: among whom is drawn who does it again", t.command);
        }
    } else if (kind == "report") {
        body["state"] = t.has("--waits-for") ? "waits" : "working";
        if (const auto what = t.value("--waits-for")) body["for"] = *what;
        if (!rest.empty()) body["text"] = rest;
    } else if (kind == "deliver") {
        if (!rest.empty()) body["text"] = rest;
        if (const auto of = t.value("--work")) body["work"] = *of;
    } else if (kind == "close") {
        if (t.has("--failed") && t.has("--disputed")) return misunderstood("--failed and --disputed are two answers", t.command);
        body["outcome"] = t.has("--failed") ? "failed" : t.has("--disputed") ? "disputed" : "accepted";
        if (body["outcome"] != "accepted" && rest.empty()) return misunderstood("why is to be said with it", t.command);
        if (!rest.empty()) body["why"] = rest;
    } else if (!rest.empty()) {
        body["why"] = rest;
    }
    if (const auto to = t.value("--to")) with["to"] = {*to};
    auto parts = parts_in(t);
    if (!parts) return refuse(kNothingSaid, parts.error(), t.json());
    if (!parts->empty()) with["parts"] = std::move(*parts);
    with["body"] = std::move(body);
    return asks(t, "matter-say", with, kNothingSaid, [&](Outside&, const Json& said) {
        Steps next {{"all that was said in it", {"luban", "matter", short_of(word(said, "in"))}}};
        if (kind == "propose" && !t.has("--to")) next.push_back({"it lies beside the work, where whoever has that finds it", {"luban", "work", "place"}});
        if (t.json()) return give(said, next);
        put("{}", word(said, "in"));
        tell_notes(said);
        return 0;
    });
}

int matter(const Typed& t) { return t.command == "matter" ? list_matters(t) : say_in_matter(t, t.command.substr(t.command.rfind(' ') + 1)); }

int task(const Typed& t) {
    Json with = Json::object();
    if (const auto of = t.value("--about")) with["about"] = class_in(*of);
    if (auto outside = Outside::here()) known_here(*outside);
    return asks(t, "tasks", with, "the open tasks are not known", [&](Outside&, const Json& all) {
        if (t.json()) return give(all);
        std::vector<std::vector<Cell>> rows;
        for (const auto& s : all) rows.push_back({short_of(word(s, "matter")), who_in(s, "from"), word(s, "about"), time_of(s.value("until", std::int64_t{0})), in_short(word(s, "what"), 60)});
        if (rows.empty()) tell("none is known here");
        else list({{"MATTER"}, {"FROM", 2}, {"ABOUT", 3}, {"UNTIL", 1}, {"WHAT", 0, Holds::words}}, rows);
        return 0;
    });
}

// ── what was done ────────────────────────────────────────────────────

int list_works(const Typed& t) {
    auto with = for_whom(t);
    if (!t.words.empty()) with["whom"] = t.words.front();
    return asks(t, "works", with, "what was done is not known", [&](Outside&, const Json& record) {
        if (t.json()) return give(record);
        std::vector<std::vector<Cell>> rows;
        for (const auto& w : record.value("works", Json::array())) {
            const auto says  = w.value("says", Json::object());
            const auto about = says.value("class", Json::array());
            std::string of;
            for (const auto& one : about) of += (of.empty() ? "" : ".") + (one.is_string() ? one.get<std::string>() : std::string{});
            rows.push_back({short_of(word(w, "work")), since(w.value("when", std::int64_t{0}), now()) + " ago", word(says, "outcome"), word(w, "standing"), of, says.value("private", false) ? "(told to nobody)" : in_short(word(says, "what"), 60)});
        }
        if (rows.empty()) tell("no work is known here");
        else list({{"WORK"}, {"WHEN", 2}, {"OUTCOME"}, {"STANDS", 1}, {"ABOUT", 3}, {"WHAT", 0, Holds::words}}, rows);
        if (record.value("split", false)) warned("There are two works of one number: this record is not to be relied on.");
        else if (!record.value("all", true)) warned("Some of it is missing here.");
        return 0;
    });
}

int write_down(const Typed& t, bool hidden) {
    constexpr std::string_view kNot = "nothing was written down";
    Json with = for_whom(t, {{"hidden", hidden}, {"what", joined_words(t.words)}, {"outcome", t.value("--outcome").value_or("completed")}, {"criterion", nullptr}, {"environment", nullptr}});
    if (const auto of = t.value("--matter")) {
        if (!is_digest(*of)) return misunderstood("--matter is its name, whole, as `luban matter <matter> --json` has it", t.command);
        with["what"] = *of;
    }
    if (const auto of = t.value("--about")) with["class"] = class_in(*of);
    if (const auto of = t.value("--environment")) with["environment"] = *of;
    if (const auto uses = t.values("--uses"); !uses.empty()) with["uses"] = uses;
    for (const auto& [option, name] : {std::pair{"--result", "result"}, {"--criterion", "criterion"}}) {
        const auto said = t.value(option);
        if (!said) continue;
        const auto digest = digest_of(*said);
        if (!digest) return refuse(kNot, digest.error(), t.json());
        if (std::string_view{name} == "result") with[name] = *digest;
        else with[name] = {{"digest", *digest}};
    }
    if (const auto text = t.value("--with")) {
        const auto given = read_json(*text);
        if (given.is_discarded() || !with["criterion"].is_object()) return misunderstood(given.is_discarded() ? "--with is a line of JSON" : "--with is what a criterion is given, and none is said", t.command);
        with["criterion"]["with"] = given;
    }
    if (with["outcome"] == "completed" && !with.contains("result")) return misunderstood("--result: what came of it is to be said of a work that was completed", t.command);
    return asks(t, "work-did", with, kNot, [&](Outside&, const Json& said) {
        if (t.json()) return give(said);
        put("{}", word(said, "work"));
        return 0;
    });
}

// Whether the work of another holds, by the criterion it names, on what came of it as it is here: whoever is to rely on it finds
// out for themselves. The criterion runs outside of whoever asks, and has nothing but the files (luban.service.plugins).
int redo(const Typed& t) {
    constexpr std::string_view kNot = "nothing was found out";
    const auto file = t.value("--result");
    if (!file) return misunderstood("--result: what came of the work is a file you have", t.command);
    return asks(t, "works", for_whom(t, {{"whom", t.words.front()}}), kNot, [&](Outside& outside, const Json& record) {
        const auto all = record.value("works", Json::array());
        const auto one = std::ranges::find_if(all, [&](const Json& w) { return word(w, "work").starts_with(t.words[1]); });
        if (one == all.end()) return refuse(kNot, {{std::format("work {}", t.words[1]), "is not known here", std::format("luban work {}", t.words.front())}}, t.json());
        const auto says      = one->value("says", Json::object());
        const auto criterion = says.value("criterion", Json{});
        if (!criterion.is_object()) return refuse(kNot, {{"the work", says.value("private", false) ? "is told to nobody" : "names no criterion: nobody can do it again", {}}}, t.json());
        const auto result = digest_of(*file);
        if (!result) return refuse(kNot, result.error(), t.json());
        if (*result != word(says, "result")) return refuse(kNot, {{*file, std::format("is not what came of that work, which is {}", word(says, "result")), {}}}, t.json());
        Handles handles;
        for (const auto& path : {std::optional{*file}, t.value("--criterion")}) {
            if (!path) continue;
            auto handle = to_be_read(path_here(*path));
            if (!handle) return refuse(kNot, {{*path, handle.error(), {}}}, t.json());
            handles.push_back(std::move(*handle));
        }
        auto found = outside.ask("work-redo", {{"criterion", word(criterion, "digest")}, {"conditions", criterion.value("with", Json{}).dump()}, {"names", {std::filesystem::path{plain(*file)}.filename().string()}}}, std::move(handles), nullptr, kLong);
        if (!found) return refuse(kNot, found.error(), t.json());
        if (t.has("--attest")) {
            const auto said = outside.ask("work-attest", for_whom(t, {{"work", (*one)["work"]}, {"says", "redone"}, {"found", (*found)["found"]}}));
            if (!said) return refuse(std::format("it was found to be `{}`, and that was not said", word(*found, "found")), said.error(), t.json());
            (*found)["digest"] = (*said)["digest"];
        }
        if (t.json()) give(*found);
        else {
            put("{}{}", word(*found, "found"), word(*found, "why").empty() ? "" : ": " + word(*found, "why"));
            if (const auto about = word(*found, "about"); !about.empty()) tell("by a criterion that says of itself: {}", about);
        }
        return word(*found, "found") == "pass" ? 0 : kNo;
    });
}

int work(const Typed& t) {
    if (t.command == "work place") return place(t);
    if (t.command == "work" || t.command == "work redo")
        if (auto outside = Outside::here()) known_here(*outside);
    if (t.command == "work") return list_works(t);
    if (t.command == "work redo") return redo(t);
    if (t.command != "work attest") return write_down(t, t.command == "work note");
    const auto how = std::ranges::count_if(std::array{"--seen", "--vouched", "--redone"}, [&](const char* one) { return t.has(one); });
    if (how != 1) return misunderstood("one of --seen, --vouched and --redone is what is said of it", t.command);
    auto with = for_whom(t, {{"work", t.words.front()}, {"says", t.has("--seen") ? "seen" : t.has("--vouched") ? "vouched" : "redone"}});
    if (const auto found = t.value("--redone")) with["found"] = *found;
    return asks(t, "work-attest", with, kNothingSaid, [&](Outside&, const Json& said) { return done(t, said); });
}

// ── what one makes of others ─────────────────────────────────────────

std::string line_of_allowance(const Json& a) {
    const auto about = word(a, "about"), why = word(a, "why");
    return std::format("{} times in thirty days, {}, {}{}", a.value("times", 0u), about.empty() ? "whatever it is about" : "about " + about, word(a, "effect"), why.empty() ? "" : std::format(" ({})", why));
}

int show_relation(const Typed& t, const Json& r) {
    if (t.json()) return give(r);
    const auto known = r.value("known", Json::object());
    Rows rows {{"name", word(r, "name")}, {"called", word(r, "called")}, {"note", word(r, "note")}, {"made known by", word(r, "by")}};
    if (known.value("known", false)) {
        rows.push_back({"says of itself", std::format("{} `{}`{}", word(known, "is"), word(known, "called"), known.value("here", false) ? ", of this system" : "")});
        rows.push_back({"answered for by", word(known, "answers")});
        rows.push_back({"is reached", known.value("reached", false) ? "yes" : "not by anything that is known here"});
        if (known.value("split", false)) rows.push_back({"", "two cards of one number are known: somebody else may have its key"});
    } else if (r.contains("known")) {
        rows.push_back({"", "no card of theirs is known here"});
    }
    for (std::string_view head = "without asking"; const auto& a : r.value("allowances", Json::array())) rows.push_back({std::string{std::exchange(head, "")}, line_of_allowance(a)});
    for (std::string_view head = "went before"; const auto& d : r.value("dealings", Json::array()) | std::views::reverse | std::views::take(5))
        rows.push_back({std::string{std::exchange(head, "")}, std::format("{} {}, {} ago", short_of(word(d, "matter")), word(d, "how"), since(d.value("when", std::int64_t{0}), now()))});
    std::erase_if(rows, [](const auto& row) { return row.back().empty(); });
    facts(rows);
    return 0;
}

int relation(const Typed& t) {
    if (t.command == "relation" && t.words.empty())
        return asks(t, "relations", for_whom(t), "whom it has to do with is not known", [&](Outside&, const Json& all) {
            if (t.json()) return give(all);
            std::vector<std::vector<Cell>> rows;
            for (const auto& r : all) {
                const auto may = r.value("allowances", Json::array());
                rows.push_back({short_of(word(r, "name")), word(r, "called"), since(r.value("since", std::int64_t{0}), now()), std::to_string(r.value("dealings", Json::array()).size()), may.empty() ? "nothing" : in_short(line_of_allowance(may.front()), 60), in_short(word(r, "note"), 40)});
            }
            if (rows.empty()) tell("nobody yet");
            else list({{"NAME"}, {"CALLED"}, {"FOR", 4}, {"MATTERS", 3, Holds::number}, {"WITHOUT ASKING", 2}, {"NOTE", 1, Holds::words}}, rows);
            return 0;
        });
    auto with = for_whom(t, {{"whom", t.words.front()}});
    if (t.command == "relation") return asks(t, "relations", with, "nothing is known of them", [&](Outside&, const Json& r) { return show_relation(t, r); });
    if (t.command == "relation forget") return asks(t, "relation-forget", with, "nobody was forgotten", [&](Outside&, const Json& said) { return done(t, said); });
    for (const auto* name : {"called", "note", "about", "effect", "why"})
        if (const auto said = t.value(std::format("--{}", name))) with[name] = *said;
    if (const auto times = t.value("--times")) {
        const auto n = number<std::uint32_t>(*times);
        if (!n && *times != "0") return misunderstood(std::format("`{}` is no number", *times), t.command);
        with["times"] = n.value_or(0);
    } else if (with.contains("about") || with.contains("effect") || with.contains("why")) {
        return misunderstood("--times: how often is what --about, --effect and --why are about", t.command);
    }
    return asks(t, "relation-set", with, "it is as it was", [&](Outside&, const Json& r) { return show_relation(t, r); });
}

// ── this node ────────────────────────────────────────────────────────

// Why a letter did not go when it was tried last, by a word of openferry.
std::string held_up(const Json& one) {
    const auto why = word(one, "why"), node = short_of(word(one, "node"));
    if (node.empty()) return "nobody is known who takes letters for them";
    if (why == "away") return std::format("node {} was not reached", node);
    if (why == "clock") return std::format("node {} has another time than this one", node);
    if (why == "nobody") return std::format("node {} takes no letters for them", node);
    if (why == "full") return std::format("node {} has no room for more", node);
    return std::format("node {} did not take it: {}", node, why);
}

// How far another clock is from this one: what is told of it is so much at least.
std::string apart(std::int64_t seconds) {
    const auto minutes = std::abs(seconds) / 60;
    const auto [n, unit] = minutes >= 2 * 1440 ? std::pair{minutes / 1440, "days"} : minutes >= 120 ? std::pair{minutes / 60, "hours"} : std::pair{minutes, "minutes"};
    return std::format("{} {} or more {}", n, unit, seconds > 0 ? "ahead of" : "behind");
}

int show_node(const Typed& t, const Json& n) {
    Steps next;
    if (!n.value("on", false)) next.push_back({"have to do with other nodes", {"luban", "node", "set"}});
    else next.push_back({"what somebody needs who is to write to you", {"luban", "node", "card", "--owner"}});
    if (t.json()) return give(n, next);
    const auto nodes = n.value("nodes", std::vector<std::string>{});
    Rows rows {{"node", word(n, "node")}, {"called", word(n, "called")}, {"owner", std::format("{}{}", word(n, "owner"), n.value("owns", false) ? "" : ", whose key is at another node")}, {"keys", "kept " + word(n, "keys")}};
    for (std::string_view head = "the owner's others"; const auto& one : nodes) {
        const auto called = word(n.value("names", Json::object()), one.c_str());
        if (one != word(n, "node")) rows.push_back({std::string{std::exchange(head, "")}, called.empty() ? one : std::format("{}, {}", called, one)});
    }
    // By what each is called, and this one as this one.
    const auto which = [&](const std::string& one) {
        const auto called = word(n.value("names", Json::object()), one.c_str());
        return one.empty() ? std::string{} : one == word(n, "node") ? "this one" : called.empty() ? short_of(one) : called;
    };
    rows.push_back({"primary", which(word(n, "primary"))});
    if (const auto admin = which(word(n, "admin")); !admin.empty())
        rows.push_back({"looked after by", n.value("own", false) ? std::format("its own admin alone, and not that of {}", admin) : word(n, "admin") == word(n, "node") ? "its admin, as the owner's others are" : std::format("its admin, and that of {}", admin)});
    if (n.value("on", false)) {
        rows.push_back({"others come in", n.contains("listens") ? "at " + word(n, "listens") : n.contains("no_door") ? "nowhere: " + word(n, "no_door") : "nowhere: this node goes to them"});
        for (std::string_view head = "is found at"; const auto& one : words_of(n, "at")) rows.push_back({std::string{std::exchange(head, "")}, one});
        for (std::string_view head = "letters go to"; const auto& one : words_of(n, "inbox")) rows.push_back({std::string{std::exchange(head, "")}, short_of(one)});
        rows.push_back({"keeps letters for", word(n, "takes")});
        rows.push_back({"joins to one another", word(n, "relays")});
        rows.push_back({"lets do here what you may", word(n, "lets")});
        rows.push_back({"tries", joined_words(words_of(n, "tries"))});
        rows.push_back({"now", std::format("{} known, {} on their way, {} kept for others", count(n.value("contacts", 0u), "other"), count(n.value("waiting", 0u), "letter"), n.value("kept", 0u))});
        for (std::string_view head = "reached now"; const auto& one : n.value("reached", Json::array())) {
            const auto there = legible(which(word(one, "node"))), by = word(one, "by");
            const auto round = std::max<std::int64_t>(one.value("round", std::int64_t{0}), 1);
            rows.push_back({std::string{std::exchange(head, "")}, by == "relay"     ? std::format("{}: through {}, {} ms there and back", there, legible(which(word(one, "relay"))), round)
                                                                  : by == "datagrams" ? std::format("{}: directly by datagrams, {} ms there and back", there, round)
                                                                                      : std::format("{}: directly, {} ms there and back", there, round)});
        }
        for (std::string_view head = "lent now"; const auto& one : n.value("lent", Json::array()))
            rows.push_back({std::string{std::exchange(head, "")}, std::format("{}: {}, for {}, {} ago; luban node end {}", legible(word(one, "node")), joined_words(words_of(one, "devices")), legible(word(one, "for")), since(one.value("since", std::int64_t{0}), now()), one.value("number", 0u))});
        for (std::string_view head = "clocks"; const auto& one : n.value("clocks", Json::array())) {
            const auto node = word(one, "node"), called = word(n.value("names", Json::object()), node.c_str());
            rows.push_back({std::string{std::exchange(head, "")}, std::format("that of {} is {} this one's: the two do not reach each other until the wrong one is set", called.empty() ? short_of(node) : called, apart(one.value("ahead", std::int64_t{0})))});
        }
        for (std::string_view head = "held up"; const auto& one : n.value("held_up", Json::array())) rows.push_back({std::string{std::exchange(head, "")}, std::format("for {}: {}", short_of(word(one, "to")), held_up(one))});
    } else {
        rows.push_back({"others", "none: what is agreed on here stays here"});
    }
    if (word(n, "held") != "kernel") rows.push_back({"", "what others write is read by a program this system does not hold to its own files"});
    std::erase_if(rows, [](const auto& row) { return row.back().empty(); });
    facts(rows);
    go_on(next);
    return 0;
}

int set_node(const Typed& t) {
    std::map<std::string, std::vector<std::string>> words;
    for (const auto& [option, value] : t.options) {
        if (option == "--off" || is_for_a_program(option)) continue;
        if (option == "--unset") words[value].clear();
        else if ((option == "--link" || option == "--introduce" || option == "--own") && value != "yes" && value != "no") return misunderstood(std::format("{} is yes or no", option), t.command);
        else words[option.substr(2)].push_back(value);
    }
    if (t.has("--off") && !words.empty()) return misunderstood("--off is all there is to say with it", t.command);
    // Two are nodes of the owner's, which are written down by their names; `none` takes the word back.
    for (const auto* name : {"admin", "primary", "try"}) {
        const auto it = words.find(name);
        if (it == words.end() || it->second.empty()) continue;
        if (it->second.back() == "none") {
            it->second.clear();
            continue;
        }
        if (std::string_view{name} == "try") continue;    // an experiment is no node
        auto       outside = Outside::here();
        const auto node    = outside ? outside->ask("node") : Answer{std::unexpected(outside.error())};
        const auto one     = node ? node_meant(*node, it->second.back()) : std::unexpected(node.error());
        if (!one) return refuse("this node is as it was", one.error(), t.json());
        it->second = {*one};
    }
    return asks(t, "node-set", {{"words", words}, {"off", t.has("--off")}}, "this node is as it was", [&](Outside& outside, const Json& said) {
        const auto now = node_that_goes_by(outside, said);
        return now ? show_node(t, *now) : refuse("it is written down, and does not answer yet", now.error(), t.json());
    });
}

int node(const Typed& t) {
    const auto what = t.command.substr(t.command.rfind(' ') + 1);
    if (t.command == "node") return asks(t, "node", Json::object(), "this node is not known", [&](Outside& outside, const Json& n) {
        const auto lent = n.value("on", false) && !outside.in_a_run() ? outside.ask("lent", Json::object()).transform([](const Json& said) { return said.value("lent", Json::array()); }).value_or(Json::array()) : Json::array();
        auto with = n;
        if (!lent.empty()) with["lent"] = lent;
        return show_node(t, with);
    });
    if (what == "end") {
        const auto number_ = number<std::uint32_t>(t.words.front());
        if (!number_) return misunderstood("the number of one, as `luban node` lists it", t.command);
        return asks(t, "lent-end", {{"number", *number_}}, "nothing was taken back", [&](Outside&, const Json& said) { return t.json() ? give(said) : (did("it is taken back"), 0); });
    }
    if (what == "set") return set_node(t);
    if (what == "pair") return pair(t);
    if (what == "card") {
        Json with {{"owner", t.has("--owner")}};
        if (t.words.empty()) return asks(t, "card", with, "there is no card", [&](Outside&, const Json& said) { return t.json() ? give(said) : (put(Stream::Out, said.value("cards", std::string{})), 0); });
        return asks(t, "agent-keys", {{"name", t.words.front()}}, "there is no card", [&](Outside& outside, const Json& keys) {
            const auto said = outside.ask("card", {{"subject", word(keys, "name")}});
            if (!said) return refuse("there is no card", said.error(), t.json());
            return t.json() ? give(*said) : (put(Stream::Out, said->value("cards", std::string{})), 0);
        });
    }
    const bool leaves = what == "rm";
    Json       with   = Json::object();
    if (leaves) with["node"] = t.words.front();
    else {
        auto text = text_given(t.words.front());
        if (!text) return refuse("nothing was done", text.error(), t.json());
        with["cards"] = std::move(*text);
    }
    if ((leaves || what == "join") && !t.has("--yes")) {
        const auto agreed = agreed_here(leaves ? std::format("Take node {} from its owner's? It is told what the others know no more.", t.words.front())
                                               : "Make this node one of the owner whose card this is? What the owner of this system said until now was said by another.");
        if (!agreed) return refuse("nothing was done", {{"this", "is for a person to agree to, and there is none at this terminal", "--yes"}}, t.json());
        if (!*agreed) return not_agreed();
    }
    return asks(t, std::format("node-{}", what), with, "nothing was done", [&](Outside&, const Json& said) {
        if (t.json()) return give(said);
        if (what == "meet") for (const auto& one : said) did("{}  {} `{}`", word(one, "name"), word(one, "is"), word(one, "called"));
        return 0;
    });
}

}  // namespace

std::optional<int> of_the_network(const Typed& t) {
    using Does = int (*)(const Typed&);
    constexpr std::pair<std::string_view, Does> all[] = {{"matter", matter}, {"task", task}, {"work", work}, {"relation", relation}, {"node", node}, {"at", at}, {"port", port}};
    const auto first = std::string_view{t.command}.substr(0, t.command.find(' '));
    const auto one   = std::ranges::find(all, first, &std::pair<std::string_view, Does>::first);
    return one == std::end(all) ? std::nullopt : std::optional{one->second(t)};
}

}  // namespace luban

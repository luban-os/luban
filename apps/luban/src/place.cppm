// luban.cli.place: what lies beside a work, in `wipublic/` of its directory (openanet 5.8): what was done in public and what others found
// of it, open tasks, and the cards of those who take part. Whoever has the work has these, and needs nothing else to find them. What
// lies there was written by anybody: it is read by the service of the nodes and not here, where it is lines that are kept or not.
export module luban.cli.place;

import std;
export import luban.cli.asking;

export namespace luban {

// What lies beside the work somebody is at is known from then on. Nothing where nothing does, and nothing where it cannot be told now.
void known_here(Outside& outside);
// `luban work place`: what one did in public is written there, beside what others wrote.
int place(const Typed& t);

// Both, each statement once: of the cards of one the latest, and no task that is over.
std::string together(std::string_view there, std::string_view more, std::int64_t now);

}  // namespace luban

module :private;

import luban.home;
import luban.ipc.files;

namespace luban {

namespace {

namespace fs = std::filesystem;

constexpr std::string_view kPlace = "wipublic";
constexpr std::string_view kFiles[] = {"cards", "works", "attests", "tasks"};

// The directory of the work somebody is at: the nearest that has such a place, or else a repository of its own; nothing where neither is.
std::optional<fs::path> work_here() {
    const auto person = Home::of_this_person().transform([](const Home& h) { return fs::path{h.person_home}; }).value_or(fs::path{});
    std::error_code none;
    for (fs::path at {path_here({})}; !at.empty() && at != person; at = at.parent_path()) {
        if (fs::is_directory(at / kPlace, none) || fs::exists(at / ".git", none)) return at;
        if (at == at.parent_path()) break;
    }
    return std::nullopt;
}

// Whether something lies there as whoever is at the work would have put it: a link leads somewhere else, and was laid by somebody who
// wants that read, or written.
bool is_plain(const fs::path& at, fs::file_type is) {
    std::error_code none;
    return fs::symlink_status(at, none).type() == is;
}

}  // namespace

std::string together(std::string_view there, std::string_view more, std::int64_t now) {
    struct One {
        std::string  text, from;
        std::int64_t when { 0 };
        bool         card { false };
    };
    std::vector<One> all;
    for (auto rest : {there, more}) {
        while (!rest.empty()) {
            // A statement is two lines, what is said and the proof of it (openself 3).
            const auto first = rest.find('\n'), second = first == rest.npos ? first : rest.find('\n', first + 1);
            const auto text  = rest.substr(0, second == rest.npos ? second : second + 1);
            const auto json  = read_json(rest.substr(0, first));
            rest.remove_prefix(text.size());
            const auto is = [&](const char* name, bool words) { return json.is_object() && json.contains(name) && (words ? json[name].is_string() : json[name].is_number_integer()); };
            if (!text.ends_with('\n') || !is("kind", true) || !is("from", true) || !is("when", false)) continue;
            One one {std::string{text}, json["from"], json["when"], json["kind"] == "card"};
            // A card that is old still says where its subject is found; all else that is over is of no use.
            if (!one.card && is("until", false) && json["until"].get<std::int64_t>() < now) continue;
            const auto same = std::ranges::find_if(all, [&](const One& other) { return other.text == one.text || (one.card && other.card && other.from == one.from); });
            if (same == all.end()) all.push_back(std::move(one));
            else if (same->when < one.when) *same = std::move(one);
        }
    }
    return all | std::views::transform(&One::text) | std::views::join | std::ranges::to<std::string>();
}

void known_here(Outside& outside) {
    const auto at = work_here();
    if (!at) return;
    Handles handles;
    Json    names = Json::array();
    if (!is_plain(*at / kPlace, fs::file_type::directory)) return;
    for (const auto name : kFiles)
        if (const auto file = *at / kPlace / name; is_plain(file, fs::file_type::regular))
            if (auto handle = to_be_read(file)) names.push_back(name), handles.push_back(std::move(*handle));
    if (!handles.empty()) static_cast<void>(outside.ask("place-read", {{"names", std::move(names)}}, std::move(handles)));
}

int place(const Typed& t) {
    constexpr std::string_view kNot = "nothing was written down";
    const auto at = (t.words.empty() ? work_here().value_or(fs::path{path_here({})}) : fs::path{path_here(t.words.front())}) / kPlace;
    Json with = Json::object();
    if (const auto name = t.value("--agent")) with["agent"] = *name;
    return asks(t, "work-place", with, kNot, [&](Outside&, const Json& said) {
        Json out = Json::array();
        const auto is_other = [&](const fs::path& what, fs::file_type is) { return !is_plain(what, is) && !is_plain(what, fs::file_type::not_found); };
        if (is_other(at, fs::file_type::directory)) return refuse(kNot, {{at.string(), "is no directory of this work", "see what is there"}}, t.json());
        for (const auto name : kFiles) {
            const auto file = at / name;
            if (is_other(file, fs::file_type::regular)) return refuse(kNot, {{file.string(), "is no file of this work", "see what is there"}}, t.json());
            auto       text = read_file(file);
            if (!text) return refuse(kNot, {{file.string(), text.error(), {}}}, t.json());
            const auto before = text->value_or("");
            const auto anew   = together(before, said.value(name, std::string{}), now());
            if (anew == before) continue;
            std::error_code ec;
            fs::create_directories(at, ec);
            if (const auto wrote = write_file(file, anew); !wrote) return refuse(kNot, {{file.string(), wrote.error(), {}}}, t.json());
            out.push_back(plain(file.string()));
        }
        const Steps next {{"whoever has the work finds it there", {"git", "add", plain(at.string())}}};
        if (t.json()) return give(Json{{"files", out}}, out.empty() ? Steps{} : next);
        for (const auto& one : out) std::println("{}", one.get<std::string>());
        if (out.empty()) std::println("all of it is there");
        else std::println("next: {}    {}", line_of(next.front()), next.front().why);
        return 0;
    });
}

}  // namespace luban

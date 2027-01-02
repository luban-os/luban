// luban.cli.windows: `luban windows <run>`: the windows of a run that has them in memory, seen as pictures and used by words: for an
// agent that tries a program, and for whoever looks at what it does. Without what is to be done they are listed.
export module luban.cli.windows;

import std;
export import luban.cli.command_tree;
import luban.run.record;

export namespace luban {

int windows(const Typed& t, RunId run);

}  // namespace luban

module :private;

import luban.home;
import luban.ipc.files;
import luban.cli.output;
import mcpplibs.os.file;
import openkal.fs;
import openkal.stream;
import openkal.types;

namespace luban {

namespace {

namespace os = mcpplibs::os;

std::optional<double> number_in(const std::string& text) {
    double n = 0;
    const auto [end, wrong] = std::from_chars(text.data(), text.data() + text.size(), n);
    return wrong == std::errc{} && end == text.data() + text.size() ? std::optional{n} : std::nullopt;
}

// What is done, and the numbers it takes by their names.
constexpr std::string_view kNumbers[][4] {{"x", "y"}, {"x", "y", "right", "down"}, {"width", "height"}};
struct Known {
    std::string_view name;
    int              numbers { -1 };    // which of the above
    std::string_view word {};
};
constexpr Known kDoings[] {{"see", -1, "file"}, {"click", 0}, {"point", 0}, {"scroll", 1}, {"resize", 2}, {"type", -1, "text"}, {"press", -1, "text"}, {"copy", -1, "text"}, {"paste"}, {"close"}};

std::string how(const Known& act) {
    std::string out = std::format("luban windows <run> {}", act.name);
    if (act.numbers >= 0)
        for (const auto n : kNumbers[act.numbers])
            if (!n.empty()) out += std::format(" <{}>", n);
    if (!act.word.empty()) out += std::format(" <{}>", act.word);
    return out;
}

// As a program is given what was chosen for it: a file to be read, or where it `saves` one to be written; a directory to be read.
std::expected<Handle, std::string> chosen(const std::filesystem::path& file, bool saves) {
    const auto name = file.string();
    const auto at   = kal::fs::locate(name.data(), name.size());
    const auto rest = at.rest >= name.size() ? std::string_view{"."} : std::string_view{name}.substr(at.rest);
    if (at.base.h == 0) return std::unexpected("is not there");
    std::error_code none;
    if (std::filesystem::is_directory(file, none)) {
        kal_dir              dir {}, read {};
        const kal_dir_rights rights {sizeof(kal_dir_rights), 0, kal::fs::dir_read_only.bits, {}};
        if (kal_fs_open_dir(at.base, rest.data(), rest.size(), &dir) != kal_ok) return std::unexpected("cannot be opened");
        const Handle whole {static_cast<std::intptr_t>(dir.h), kal::kind::dir};
        if (kal_fs_dir_attenuate(dir, &rights, &read) != kal_ok) return std::unexpected("cannot be given to be read alone");
        return Handle{static_cast<std::intptr_t>(read.h), kal::kind::dir};
    }
    if (!saves) return to_be_read(file);
    kal_file   one {};
    const auto how = kal::fs::open::write | kal::fs::open::create;    // one that is there keeps what it holds until the program writes
    const int  r   = kal_fs_open(at.base, rest.data(), rest.size(), how.bits, &one);
    if (r != kal_ok) return std::unexpected(r == kal_err_not_found ? "is not there" : r == kal_err_permission ? "is not yours to open" : r == kal_err_again ? "is held by another program" : "cannot be opened");
    return Handle{static_cast<std::intptr_t>(one.h), kal::kind::file};
}

int list_windows(const Typed& t, RunId run, const Json& said) {
    const auto of   = std::to_string(run);
    const auto asks = said.value("asks", Json::array()), all = said.value("windows", Json::array());
    Steps next;
    if (!all.empty()) next.push_back({"see the last one", {"luban", "windows", of, "see", "window.png"}}), next.push_back({"press there", {"luban", "windows", of, "click", "<x>", "<y>"}});
    if (!asks.empty()) next.push_back({"give it a file", {"luban", "windows", of, "choose", "<file>"}});
    if (t.json()) return give(said, next);
    const auto attached = said.value("attached", std::vector<std::string>{});
    if (all.empty() && asks.empty() && attached.empty()) tell("run {} has no window now", run);
    for (const auto& where : attached) tell("a person has them on a desktop{}", where.empty() ? "" : std::format(" at {}", where));
    std::vector<std::vector<Cell>> rows;
    for (const auto& w : all) rows.push_back({std::to_string(w.value("window", 0)), std::format("{}x{}", w.value("width", 0), w.value("height", 0)), std::to_string(w.value("frames", std::uint64_t{0})), legible(w.value("title", std::string{}))});
    if (!rows.empty()) list({{"WINDOW"}, {"SIZE", 1}, {"PICTURES", 2, Holds::number}, {"TITLE", 0, Holds::text}}, rows);
    for (const auto& a : asks) tell("it asks for {}: {}", legible(a.value("what", std::string{})), legible(a.value("title", std::string{})));
    go_on(next);
    return 0;
}

}  // namespace

int windows(const Typed& t, RunId run) {
    const std::vector<std::string> words {t.words.begin() + 1, t.words.end()};
    const auto does = words.empty() ? std::string{"list"} : words.front();
    Json    with {{"run", run}, {"do", does}};
    Handles handles;
    std::vector<os::file> files;
    std::error_code none;
    std::string     into;
    if (const auto one = t.value("--window")) {
        const auto n = number_in(*one);
        if (!n) return misunderstood(std::format("`{}` is no number of a window", *one), t.command);
        with["window"] = static_cast<std::uint32_t>(*n);
    }
    if (const auto button = t.value("--button")) with["button"] = *button;
    if (const auto times = t.value("--times")) with["times"] = static_cast<int>(number_in(*times).value_or(1));
    if (does == "choose") {
        auto outside = Outside::here();
        const auto is = outside ? outside->ask("windows", {{"run", run}, {"do", "list"}}) : std::unexpected(outside.error());
        if (!is) return refuse("nothing was chosen", is.error(), t.json());
        const auto asks  = is->value("asks", Json::array());
        const bool saves = !asks.empty() && asks.front().value("what", std::string{}) == "save";
        std::vector<std::string> names;
        for (const auto& name : words | std::views::drop(1)) {
            auto one = chosen(std::filesystem::absolute(name, none).lexically_normal(), saves);
            if (!one) return refuse("nothing was chosen", {{name, one.error(), {}}}, t.json());
            names.push_back(plain(std::filesystem::path{name}.filename().string()));
            handles.push_back(std::move(*one));
        }
        with["names"] = names;
    } else if (does != "list") {
        const auto act = std::ranges::find(kDoings, does, &Known::name);
        if (act == std::end(kDoings))
            return misunderstood(std::format("`{}` is nothing that is done with a window: {}, choose, attach", does, kDoings | std::views::transform(&Known::name) | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>()), t.command);
        std::size_t at = 1;
        if (act->numbers >= 0)
            for (const auto name : kNumbers[act->numbers]) {
                if (name.empty()) break;
                const auto n = at < words.size() ? number_in(words[at++]) : std::nullopt;
                if (!n) return misunderstood(how(*act), t.command);
                if (name == "x" || name == "y") with[name] = *n;
                else with[name] = static_cast<std::int64_t>(*n);
            }
        if (!act->word.empty()) {
            if (at >= words.size()) return misunderstood(how(*act), t.command);
            if (act->word == "file") into = words[at++];
            else with["text"] = words[at++];
        }
        if (at != words.size()) return misunderstood(how(*act), t.command);
        if (does == "see") {
            auto file = os::file::open(into, {.read = true, .write = true, .create = true, .truncate = true});
            if (!file) return refuse("it is not seen", {{into, file.error().message(), {}}}, t.json());
            const auto stream = kal_stream_of(kal_handle{kal::kind::file, file->handle()});
            handles.push_back(Handle::lent(static_cast<std::intptr_t>(stream.h), kal::kind::stream));
            files.push_back(std::move(*file));
        }
    }
    auto outside = Outside::here();
    if (!outside) return refuse("the windows are not known", outside.error(), t.json());
    const auto said = outside->ask("windows", with, std::move(handles));
    if (!said) {
        files.clear();
        if (!into.empty()) std::filesystem::remove(into, none);    // nothing is in it
        return refuse(does == "list" ? "the windows are not known" : "nothing was done", said.error(), t.json());
    }
    if (does == "list") return list_windows(t, run, *said);
    if (t.json()) return give(*said);
    if (does == "paste") put("{}", said->value("text", std::string{}));
    if (does == "see") did("{}: {}x{}", into, said->value("width", 0), said->value("height", 0));
    return 0;
}

}  // namespace luban

// luban.cli.aflow: `luban aflow`, a file of code that asks for one thing after another (openas 10). Its engine is a run that has nothing
// (luban.service.runs.flows); what it asks for is done here, where whoever asked for the flow is, by this luban with `--json`: so it is
// judged, answered and recorded as it would be alone.
export module luban.cli.aflow;

import std;
export import luban.cli.command_tree;
export import luban.ipc.client;

export namespace luban {

int aflow(const Typed& t);

// What a request of the code is, given as a command: the words after `luban`, or why there are none.
std::expected<std::vector<std::string>, std::string> words_of(std::string_view verb, const Json& arguments, const Json& options);

}  // namespace luban

module :private;

import luban.authority.verbs;
import luban.cli.asking;
import luban.cli.output;
import luban.home;
import luban.home.config;
import luban.home.programs;
import mcpplibs.os.interrupt;
import mcpplibs.os.process;

namespace luban {

namespace {

namespace os = mcpplibs::os;
using namespace std::chrono_literals;

constexpr std::size_t kOfAProgram = 4 << 20;    // bytes of what one it starts writes; the end is left out, which is said
constexpr int         kNothingRan[] = {kAsked, 125, 126, 127};    // where `luban run` started none

std::optional<std::string> as_text(const Json& value) {
    if (value.is_string()) return value.get<std::string>();
    if (value.is_number()) return value.dump();
    return std::nullopt;
}

// `hideSecretsIn` is `--hide-secrets-in`.
std::optional<std::string> option_of(std::string_view word) {
    std::string out {"--"};
    for (const char c : word)
        if (c >= 'A' && c <= 'Z') out += '-', out += static_cast<char>(c - 'A' + 'a');
        else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-') out += c;
        else return std::nullopt;
    return out.size() > 2 ? std::optional{out} : std::nullopt;
}

Json refusal(std::string_view where, std::string what) { return {{"code", "invalid-argument"}, {"why", to_json(Problems{{std::string{where}, std::move(what), {}}})}}; }

struct Did {
    int                      status { 1 }, ended { 1 };    // whether it was done; and what the program ended with
    Json                     said;
    std::vector<std::string> words;
};

Did does(std::uint64_t flow, const Json& asked) {
    const auto verb  = asked.at("verb").get<std::string>();
    const auto words = words_of(verb, asked.at("args"), asked.at("options"));
    if (!words) return {.said = refusal(verb, words.error())};
    Did out {.words = {"luban"}};
    out.words.append_range(*words);
    auto with = *words;
    with.insert_range(with.begin(), std::vector<std::string>{std::string{kFlow}, std::format("{}:{}", flow, asked.at("n").get<std::uint32_t>()), "--json"});
    const auto command = command_of(Part::luban, with);
    os::process::spawn_options how {.program = command.front(), .args = {command.begin() + 1, command.end()}};
    // How long it takes is the flow's own to say.
    const auto ran = os::process::run(how, os::process::bounds{.hard = 24h, .out_limit = kOfAProgram});
    if (!ran) return out.said = {{"code", "failed"}, {"why", to_json(Problems{{"luban", ran.error().message(), {}}})}}, out;
    out.status = out.ended = ran->status.shell_code();
    auto       answer  = read_json(ran->out);
    const bool refused = answer.is_object() && answer.contains("code") && answer.contains("why");
    const bool program = (verb == "run.start" || verb == "run.beside" || verb == "skill.run") && !std::ranges::contains(*words, "--detach") && !std::ranges::contains(*words, "--explain");
    if (program && !(refused && std::ranges::contains(kNothingRan, out.status))) {
        // How a program ended is an answer, and no failure of what asked for it.
        out.status = 0;
        out.said   = {{"exitCode", out.ended}, {"out", ran->out}, {"err", ran->err}};
        if (ran->out_truncated || ran->err_truncated) out.said["cut"] = true;
    } else if (!answer.is_discarded() && !answer.is_null()) out.said = std::move(answer);
    else if (out.status == 0) out.said = ran->out.empty() ? Json{} : Json(ran->out);
    else out.said = {{"code", "failed"}, {"why", to_json(Problems{{verb, ran->err.empty() ? std::format("ended with {}", out.status) : ran->err, {}}})}};
    return out;
}

// What was done, said to a person: each request that changed something, and how it is taken back.
void tell_what_was_done(const Json& end) {
    std::vector<std::vector<Cell>> rows;
    Steps                          back;
    const bool                     tried = end.value("tried", false);
    for (const auto& d : end.value("did", Json::array())) {
        const auto words = d.value("request", std::vector<std::string>{});
        const auto ended = d.value("exitCode", 1);
        rows.push_back({std::to_string(d.value("n", 0)), joined_words(words), d.contains("run") ? std::format("run {}", d["run"].dump()) : "", tried ? Cell{"not done", Tone::quiet} : ended == 0 ? Cell{"done", Tone::good} : Cell{std::format("ended with {}", ended), Tone::bad}});
        if (d.contains("undo")) back.push_back({"take it back", d["undo"].get<std::vector<std::string>>()});
    }
    if (tried) heading("what it would have done; from the first of these on it may go another way");
    else if (!rows.empty()) heading("what it did");
    if (!rows.empty()) list({{""}, {"", 0, Holds::text}, {"", 1}, {""}}, rows);
    go_on(back);
}

}  // namespace

std::expected<std::vector<std::string>, std::string> words_of(std::string_view name, const Json& arguments, const Json& options) {
    const auto command = is_verb(name) && for_a_flow(verb(name)) ? command_of(name) : std::string{};
    if (command.empty()) return std::unexpected("is nothing a flow asks for");
    auto out = command | std::views::split(' ') | std::ranges::to<std::vector<std::string>>();
    for (const auto& given : options.items()) {
        const auto& word  = given.key();
        const auto& value = given.value();
        const auto option = option_of(word);
        if (!option) return std::unexpected(std::format("has no option `{}`", word));
        if (value.is_null() || value == false) continue;
        if (value == true) {
            out.push_back(*option);
            continue;
        }
        for (const auto& one : value.is_array() ? value : Json::array({value})) {
            const auto text = as_text(one);
            if (!text) return std::unexpected(std::format("takes a text, a number, or a list of them for `{}`", word));
            out.push_back(std::format("{}={}", *option, *text));
        }
    }
    if (arguments.empty()) return out;
    out.push_back("--");    // whatever a word of it begins with, it is none of luban's options
    for (const auto& one : arguments) {
        auto text = as_text(one);
        if (!text) return std::unexpected("takes texts and numbers");
        out.push_back(std::move(*text));
    }
    return out;
}

int aflow(const Typed& t) {
    constexpr std::string_view kNot = "the action flow was not begun";
    const auto file = t.words.front();
    auto       text = text_given(file);
    if (!text) return refuse(kNot, text.error(), t.json());
    Json with {{"text", std::move(*text)}, {"may", t.values("--may")}, {"ask", t.has("--ask")}, {"try", t.has("--try")}, {"person", persons_name()}, {"work", path_here({})}};
    if (const auto say = t.value("--say")) with["say"] = *say;
    if (const auto args = t.value("--args")) {
        with["args"] = read_json(*args);
        if (with["args"].is_discarded()) return misunderstood("`--args` takes JSON, as in '{\"over\": 3600}'", t.command);
    }
    if (const auto n = t.value("--requests")) {
        std::uint32_t most = 0;
        const auto [end, wrong] = std::from_chars(n->data(), n->data() + n->size(), most);
        if (wrong != std::errc{} || end != n->data() + n->size() || most == 0) return misunderstood(std::format("`{}` is no number of requests", *n), t.command);
        with["requests"] = most;
    }
    if (const auto time = t.value("--time")) {
        const auto most = read_time(*time);
        if (!most) return misunderstood(std::format("`{}` is no time, as in 5m", *time), t.command);
        with["seconds"] = most->count();
    }
    if (const auto size = t.value("--memory")) {
        const auto most = read_bytes(*size);
        if (!most) return misunderstood(std::format("`{}` is no size, as in 128M", *size), t.command);
        with["bytes"] = *most;
    }
    auto outside = Outside::here();
    if (!outside) return refuse(kNot, outside.error(), t.json());
    const auto begun = outside->ask("flow", with);
    if (!begun) return refuse(kNot, begun.error(), t.json());
    const auto id = begun->at("run").get<RunId>();

    // Whoever ends this ends the flow: what it is at ends as it would alone, and nothing else begins.
    std::jthread asking;
    const std::stop_callback ended_here {os::interrupt::token(), [&] {
        asking = std::jthread([&] { static_cast<void>(outside->ask("stop", {{"run", id}})); });
    }};

    std::mutex                       lock;
    std::map<std::uint32_t, Did>     those;
    std::vector<std::string>         printed;
    std::map<std::uint32_t, std::jthread> at_work;    // the last: they end before what they use
    Json end;
    for (;;) {
        auto next = outside->wait("flow-next", {{"run", id}});
        if (!next) return refuse("how the action flow ended is not known", next.error(), t.json());
        for (const auto& line : next->value("print", std::vector<std::string>{})) {
            if (t.json()) printed.push_back(line);
            else put("{}", legible(line, true));
        }
        if (next->contains("end")) {
            end = std::move((*next)["end"]);
            break;
        }
        if (!next->contains("verb")) continue;
        const auto n = next->at("n").get<std::uint32_t>();
        at_work.emplace(n, [&, n, asked = std::move(*next)] {
            auto did = does(id, asked);
            static_cast<void>(outside->ask("flow-did", {{"run", id}, {"n", n}, {"status", did.status}, {"exitCode", did.ended}, {"said", did.said}, {"request", did.words}}));
            did.said = {};
            const std::scoped_lock held{lock};
            those.emplace(n, std::move(did));
        });
        // Those that are done are put away.
        const std::scoped_lock held{lock};
        std::erase_if(at_work, [&](const auto& one) { return those.contains(one.first); });
    }
    at_work.clear();
    // Which command each was; and what was still at work when the code had ended is over by now.
    for (auto& d : end["did"]) {
        const auto n = d["n"].get<std::uint32_t>();
        if (const auto it = those.find(n); it != those.end()) {
            d["request"] = it->second.words;
            if (!d.contains("exitCode")) d["exitCode"] = it->second.ended;
        } else if (auto words = words_of(d["verb"].get<std::string>(), d["args"], d["options"])) {
            words->insert(words->begin(), "luban");
            d["request"] = *words;
        }
        d.erase("args"), d.erase("options");
    }
    const auto status = end.value("exitCode", 1);
    const auto error  = end.value("error", Json{});
    // `tidy.ts:3:7`, as compilers say it.
    const auto of = [&](const Json& e) {
        const auto name = file == "-" ? std::string{"flow.ts"} : plain(std::filesystem::path{file}.filename().string());
        const auto at   = e.value("at", std::string{});
        return at.empty() ? name + ":" : std::format("{}{}:", name, at.substr(std::min(at.find(':'), at.size())));
    };
    if (t.json()) {
        end.erase("exitCode");
        if (error.is_object()) {
            // As every refusal is said (docs/94-for-programs.md).
            end.erase("error");
            end["code"] = error.value("code", std::string{"failed"});
            end["why"]  = to_json(Problems{{of(error), error.value("message", std::string{"failed"}), error.value("hint", std::string{})}});
            if (error.contains("next")) end["next"] = error["next"];
        }
        end["printed"] = printed;
        return give(std::move(end)), status;
    }
    if (end.contains("result")) put("{}", legible(end["result"].is_string() ? end["result"].get<std::string>() : end["result"].dump(2), true));
    if (error.is_object()) {
        tell_why("the action flow has failed", {{of(error), error.value("message", std::string{"failed"}), error.value("hint", std::string{})}});
    }
    tell_what_was_done(end);
    return status;
}

}  // namespace luban

// luban.cli.host: `luban host`: the computer a run was started on, as a program in the run has it: what of it is let and who said so, a
// link or a file opened there, what is copied there, and a port of it. A command there is a run as any other (luban.cli.commands).
export module luban.cli.host;

import std;
export import luban.cli.command_tree;

export namespace luban {

int host(const Typed& t);

}  // namespace luban

module :private;

import luban.cli.asking;
import luban.ipc.client;
import luban.ipc.ends;
import luban.ipc.wire;
import luban.run.host;
import mcpplibs.os.interrupt;
import mcpplibs.os.net;

namespace luban {

namespace {

namespace os = mcpplibs::os;
using namespace std::chrono_literals;

// What somebody who can run a command there has: said wherever that is let, and never as if it were held.
using Rows = std::vector<std::vector<std::string>>;

constexpr std::string_view kNothingHolds = "whoever may run commands there is held by nothing: one of them can change what is let here, and what luban keeps";

int show(const Typed& t) {
    return asks(t, "host", Json::object(), "the host is not known", [&](Outside&, const Json& h) {
        if (t.json()) return give(h);
        const auto where = std::format("{} {}", word(h, "system"), word(h, "processor"));
        if (!h.value("within", false)) {
            facts({{"the host", where}, {"", h.contains("run") ? "nothing holds this run: it is on the host" : "this is asked there, outside of every run"}});
            return 0;
        }
        const auto may = read_host_may(h);
        if (!may) return refuse("the host is not known", {{"what is let", "does not read", {}}}, false);
        constexpr std::string_view does[] = {"tell its person something", "open links and files there", "read and replace what is copied there", "reach what listens there", "run commands there"};
        Rows rows {{"the host", where}, {"of it is let", std::format("{}, by {}", may->level, may->by.empty() ? "default" : may->by)}};
        for (std::size_t i = 0; i < kOfHost.size(); ++i) {
            const auto& one = may->kinds[i];
            rows.push_back({std::string{kOfHost[i]}, std::format("{}: {}", !one.only.empty() ? in_words(one) + " alone" : one.lets == Lets::yes ? "let" : one.lets == Lets::ask ? "asked for the first time" : "refused", does[i])});
        }
        facts(rows);
        if (runs_there(*may)) tell("{}", kNothingHolds);
        return 0;
    });
}

// A port there is at the same one here, or another, for programs of this run, until this ends.
int port(const Typed& t) {
    constexpr std::string_view kNot = "no port is here for it";
    const auto there = number<std::uint16_t>(t.words.front());
    const auto here  = t.words.size() > 1 ? number<std::uint16_t>(t.words[1]) : there;
    if (!there || !here) return misunderstood("a port of the host, and one here where it is to be another: `luban host port 5432 8432`", t.command);
    auto outside = Outside::here();
    if (!outside) return refuse(kNot, outside.error(), t.json());
    const auto reached = [&]() -> std::expected<std::shared_ptr<os::ipc::connection>, Problems> {
        Handles    brought;
        const auto said = outside->ask("host-port", {{"port", *there}}, {}, &brought);
        if (!said) return std::unexpected(said.error());
        auto came = given_end(std::move(brought));
        if (!came) return refused(std::format("port {}", *there), "did not come whole");
        return came;
    };
    // Whether it may, and whether somebody is there, is known before anybody comes.
    if (const auto first = reached(); !first) return refuse(kNot, first.error(), t.json());
    auto listener = os::net::listen({os::net::address::loopback_v4(), *here});
    if (!listener) return refuse(kNot, {{std::format("port {}", *here), "is taken here", std::format("luban host port {} <another>", *there)}}, t.json());
    const auto at = os::net::local(*listener).transform([](const os::net::endpoint& is) { return is.to_string(); }).value_or("");
    if (t.json()) give_at_once({{"at", at}, {"port", *there}}, "port");
    else tell("{} is {} of the host, until this ends (Ctrl-C)", at, *there);
    while (!os::interrupt::token().stop_requested()) {
        auto came = listener->accept_for(200ms);
        if (!came) return refuse(kNot, {{at, came.error().message(), {}}}, t.json());
        if (!*came) continue;
        auto far = reached();
        if (!far) continue;
        std::thread([one = std::make_shared<os::ipc::connection>(std::move(**came)), far = *far] { relay(side_of(one), side_of(far)); }).detach();
    }
    return 0;
}

}  // namespace

int host(const Typed& t) {
    const auto what = t.command == "host" ? std::string{} : t.command.substr(5);
    if (what.empty()) return show(t);
    if (what == "port") return port(t);
    if (what == "open") {
        std::error_code none;
        return asks(t, "host-open", {{"what", t.words.front()}, {"work", plain(std::filesystem::current_path(none).string())}}, "nothing was opened", [&](Outside&, const Json& said) { return done(t, said); });
    }
    if (what == "copy") {
        const auto text = t.words.empty() ? text_given("-") : std::expected<std::string, Problems>{t.words | std::views::join_with(' ') | std::ranges::to<std::string>()};
        if (!text) return refuse("nothing was copied", text.error(), t.json());
        return asks(t, "host-copy", {{"text", *text}}, "nothing was copied", [&](Outside&, const Json& said) { return done(t, said); });
    }
    return asks(t, "host-paste", Json::object(), "what is copied is not known", [&](Outside&, const Json& said) {
        if (t.json()) return give(said);
        const auto text = said.value("text", std::string{});
        return put_text(Stream::Out, text), 0;
    });
}

}  // namespace luban

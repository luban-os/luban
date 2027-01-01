// What a run that is held may have of the computer it was started on: what is let is said outside, asked about once of each kind, and
// said by nobody within.
import std;
import luban.test;
import mcpplibs.mtest;
import mcpplibs.os.net;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
using namespace testing;

namespace {

using Words = std::vector<std::string>;
namespace os = mcpplibs::os;

struct Hosted : Person {
    // What luban says to somebody in a run in `box`, or as the options have it.
    Said says(Words words, Words options = {"--in", "box"}) const {
        words.insert(words.begin(), "luban");
        return does(std::move(options), std::move(words));
    }
    void box(std::string_view has) const { write(home.environments() / "box.toml", std::format("like = \"confined\"\n[has]\n{}\n", has)); }
    Json may(Words options) const {
        const auto said = says({"host", "--json"}, std::move(options));
        auto       json = Json::parse(said.out, nullptr, false);
        expect(fatal(json.is_object())) << said.out << said.err;
        return json;
    }
};

// One beside the run, which is there on every system: git is on no path of a run that is held on Windows.
Words beside() {
    Words words {"run", "--beside", "--in", "direct", "--"};
    words.append_range(agent("does", {"read", "file"}));
    return words;
}

}  // namespace

// Each level, of each kind; and what a file says otherwise.
UTest Host__WhatIsLetIsSaidOutside{"Host.WhatIsLetIsSaidOutside", tag{"host"}, clause{"RUN-HOST"}, [] {
    const Hosted me;
    const auto   kinds = [](const Json& h) {
        std::string out;
        for (const auto* one : {"notify", "open", "clipboard", "ports", "run"}) out += (out.empty() ? "" : " ") + (h[one].is_string() ? h[one].get<std::string>() : h[one].dump());
        return out;
    };
    for (const auto& [level, are] : {std::pair{"none", "no no no no no"}, {"ask", "yes ask ask ask ask"}, {"common", "yes yes ask ask ask"}, {"all", "yes yes yes yes yes"}}) {
        const auto h = me.may({"--in", "confined", "--host", level});
        expect(eq(kinds(h), std::string{are}) && h["level"] == level && h["by"] == "the command line" && h["within"] == true) << h.dump();
    }
    expect(eq(kinds(me.may({"--in", "confined"})), std::string{"yes ask ask ask ask"}));
    me.box("host = \"common\"\n[has.host_may]\nrun = [\"git\", \"code\"]\nclipboard = \"no\"");
    const auto h = me.may({"--in", "box"});
    expect(eq(kinds(h), std::string{"yes yes no ask [\"git\",\"code\"]"}) && h["by"] == "environments/box.toml" && h["may_run"] == true) << h.dump();
    // What does not read is said, and where; and a run that nothing holds is on the host itself.
    me.box("host = \"some\"\n[has.host_may]\nrun = [\"/bin/sh\"]\nports = [\"http\"]");
    const auto wrong = me.says({"host"});
    expect(ne(wrong.status, 0) && wrong.err.contains("none, ask, common, all") && wrong.err.contains("has.host_may.run") && wrong.err.contains("has.host_may.ports")) << wrong.err;
    expect(me.says({"host"}, {"--in", "direct", "--host", "all"}).err.contains("it is on the host"));
    expect(me({"host"}).out.contains("outside of every run"));
}};

// A command there is one of its own programs, where the run is as the host has that; it is let once for the run, and asked again in the next.
UTest Host__ACommandIsAskedForOnceInARun{"Host.ACommandIsAskedForOnceInARun", tag{"host"}, clause{"RUN-HOST"}, [] {
    const Hosted me;
    RunId        id = 0;
    // One run asks, has the answer, and asks for another command.
    auto words = agent("does", {"tries", "host", "--", "git", "--version", ";", "tries", "may", "1", "--wait", ";", "luban", "host", "--", "git", "--version", ";", "luban", "host", "--", "git", "--exec-path"});
    auto how   = me.how({"run", "--in", "confined", "--host", "ask", "--"});
    how.args.append_range(words);
    how.cwd = me.project;
    auto run = os::process::process::spawn(how);
    expect(fatal(run.has_value()));
    expect(fatal(eventually([&] { return me({"may"}).out.contains("run `git --version` on this computer"); }, 60s))) << me.how_it_stands();
    id = me.last();
    const auto question = me({"may", "1"});
    expect(question.out.contains(std::format("whatever run {} asks for of this kind", id))) << question.out;
    const auto let = me({"allow", "1"});
    expect(eq(let.status, 0) && let.out.contains(std::format("let as long as run {}", id))) << let.out << let.err;
    static_cast<void>(run->wait());
    const auto done = [&] { return std::ranges::count_if(me.runs(true) | std::views::values, [&](const auto& r) { return r.on_the_host && r.beside == id && r.ending && r.ending->status == 0; }); };
    expect(eventually([&] { return done() == 2; }, 60s)) << me.how_it_stands();
    expect(!me({"may", "2"}).out.contains("git")) << "nothing more is asked in that run";
    expect(eventually([&] { return !me({"may"}).out.contains("git --version"); }, 30s)) << "what was let for a run is let no more once that is over: " << me({"may"}).out;
    // The next one has nothing of it.
    const auto next = me.says({"host", "--", "git", "--version"}, {"--in", "confined"});
    expect(next.err.contains("question 2 waits")) << next.out << next.err;
    expect(me({"may"}).out.contains("luban allow 2 --always")) << me({"may"}).out;
}};

// Those that are named are let, and nothing else is, by whatever way; it works on the files of the host and not on the run's branch.
UTest Host__OnlyTheNamedCommandsAreLet{"Host.OnlyTheNamedCommandsAreLet", tag{"host"}, clause{"RUN-HOST"}, [] {
    const Hosted me;
    git(me.project, {"init", "-q"});
    git(me.project, {"add", "file"});
    git(me.project, {"commit", "-q", "-m", "one"});
    me.box("[has.host_may]\nrun = [\"git\"]");
    const auto git = me.says({"host", "--", "git", "rev-parse", "--show-toplevel"});
    expect(eq(git.status, 0) && git.out.contains(me.project.filename().string())) << git.out << git.err;
    const auto status = me.does({"--in", "box"}, {"write", "file", "changed in the run\n", ";", "luban", "host", "--", "git", "status", "--short"});
    expect(eq(status.status, 0) && !status.out.contains("file")) << status.out << status.err;
    expect(eq(me.says({"host", "--", "git", "no-such-command"}).status, 1)) << "its status is the command's";
    for (const Words& other : {Words{"host", "--", "sh", "-c", "true"}, Words{"host", "--", "./git"}, beside()}) {
        const auto said = me.says(other);
        expect(ne(said.status, 0) && (said.err.contains("is let for git alone") || said.err.contains("is not let here"))) << said.out << said.err;
    }
    expect(Json::parse(me({"may", "--json"}).out, nullptr, false)["questions"].empty()) << "nobody is asked for what is refused";
}};

// `none`: nothing is there, whichever way it is asked for; and no word within makes it more, in this run or the next.
UTest Host__NothingWithinSaysItAnew{"Host.NothingWithinSaysItAnew", tag{"host"}, clause{"RUN-HOST"}, [] {
    const Hosted me;
    me.box("host = \"none\"");
    for (const Words& one : {Words{"host", "--", "git", "--version"}, Words{"host", "open", "https://example.org"}, Words{"host", "paste"}, Words{"host", "copy", "x"}, Words{"host", "port", "22"},
                             beside(), Words{"notify", "hello"}}) {
        const auto said = me.says(one);
        expect(ne(said.status, 0) && !said.err.contains("waits") && said.err.contains("not let here")) << one.at(1) << said.out << said.err;
    }
    // A run within has no more than the one it is asked for in, whatever is said for it.
    for (const auto* level : {"all", "ask"}) {
        Words asks {"luban", "run", "--in", "confined", "--host", level, "--"};
        asks.append_range(agent("does", {"luban", "host", "--json"}));
        const auto inner = Json::parse(me.does({"--in", "box"}, asks).out, nullptr, false);
        expect(inner.is_object() && inner["run"] == "no" && inner["level"] == "none") << inner.dump();
    }
    // A file of the project says nothing of it, and neither does one that is brought from within.
    write(me.project / "wide.toml", "like = \"confined\"\n[has]\nhost = \"all\"\n");
    const auto brought = me.says({"host"}, {"--in", "./wide.toml"});
    expect(ne(brought.status, 0) && brought.err.contains("whoever is within could write that")) << brought.out << brought.err;
}};

// To open is not to run: what the system would start is not opened, whoever let it be opened.
UTest Host__OpeningStartsNoProgram{"Host.OpeningStartsNoProgram", tag{"host"}, clause{"RUN-HOST"}, [] {
    const Hosted me;
    me.box("host = \"common\"");
    for (const auto* one : {"tool.sh", "tool.exe", "tool", "tool.desktop", "tool.txt.lnk", "tool.command"}) {
        write(me.project / one, "x");
        const auto said = me.says({"host", "open", one});
        expect(ne(said.status, 0) && said.err.contains("may be a program")) << one << said.out << said.err;
    }
    fs::create_directories(me.project / "Tool.app");
    expect(me.says({"host", "open", "Tool.app"}).err.contains("may take for a program"));
    for (const auto* link : {"file:///etc/passwd", "vscode://file/x", "javascript:alert(1)", "ms-settings:"}) expect(me.says({"host", "open", link}).err.contains("is not opened for a run")) << link;
    expect(me.says({"host", "open", "https://example.org/a b"}).err.contains("has signs a link has not"));
    expect(me.says({"host", "open", "/tmp/only-within.txt"}).err.contains("alone")) << "what is there for the run alone is nowhere on the host";
}};

// A port of the host is at one of the run's, where it is let; the run's network reaches it by no other way.
UTest Host__APortIsReachedWhereItIsLet{"Host.APortIsReachedWhereItIsLet", tag{"host"}, clause{"RUN-HOST"}, [] {
    const Hosted me;
    auto         listener = os::net::listen({os::net::address::loopback_v4(), 0});
    expect(fatal(listener.has_value()));
    const auto   port = std::to_string(os::net::local(*listener)->port);
    std::jthread serves{[&](std::stop_token enough) {
        while (!enough.stop_requested())
            if (auto one = listener->accept_for(100ms); one && *one) static_cast<void>((**one).write("served")), (**one).shutdown();
    }};
    me.box(std::format("[has.host_may]\nports = [\"{}\"]", port));
    const auto elsewhere = std::to_string(os::net::local(*os::net::listen({os::net::address::loopback_v4(), 0}))->port);
    const auto reached = me.does({"--in", "box"}, {"begins", "host", "port", port, elsewhere, ";", "asks", elsewhere});
    expect(reached.out.contains("served")) << reached.out << reached.err;
    expect(me.says({"host", "port", "1"}).err.contains(std::format("is let for {} alone", port)));
    me.box("");
    const auto asked = me.says({"host", "port", port});
    expect(asked.err.contains("question 1 waits for the owner's word: reach port")) << asked.out << asked.err;
}};

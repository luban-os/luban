// A run goes on at another node of its owner's: with its files and with what it had in hand, from where it was; and whatever ends or is
// lost on the way, never do two of them act.
import std;
import luban.test;
import luban.test.nodes;
import mcpplibs.mtest;
import mcpplibs.os.env;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
using namespace testing;

namespace {

struct Counted {
    int         last { 0 }, term { 0 };
    std::string wrong;
};
// The numbers it wrote are each one more than the one before it, and no term is smaller than the one before it: whichever node wrote it.
Counted counted(const fs::path& log) {
    Counted out;
    for (const auto& line : lines(read(log))) {
        int number = 0, term = 0;
        std::istringstream{line} >> number >> term;
        if (number != out.last + 1 || term < out.term) out.wrong += std::format("{} {} after {} {}; ", number, term, out.last, out.term);
        out.last = number, out.term = term;
    }
    return out;
}

// Two nodes of one owner that try it, a person at each with a home of their own, and a directory at the first.
struct Two {
    Luban    lap, study;
    fs::path work = lap.here / "work", log = lap.here / "log";

    explicit Two(bool tried = true) {
        for (auto* one : {&lap, &study}) one->lives_in(one->scratch->at / "person");
        become_of_one_owner(study, lap);
        if (tried)
            for (const auto* one : {&lap, &study}) expect(fatal(eq((*one)({"node", "set", "--lets", "domain"}).status, 0) && eq((*one)({"setup", "--try", "move"}).status, 0)));
        git(lap.here, {"init", "-q", "work"});
        write(work / "file", "original\n");
        git(work, {"add", "."});
        git(work, {"commit", "-qm", "first"});
    }
    Said at(const Luban& node, Words words) const {
        auto how = node.how(std::move(words));
        how.cwd  = work;
        const auto done = os::process::run(how, os::process::bounds{.hard = 240s});
        expect(fatal(done.has_value()));
        return {done->status.shell_code(), done->out, done->err};
    }
    // The first run, going on by itself.
    void begins(Words program, Words options = {"--branch"}) const {
        Words words {"run", "--detach"};
        words.append_range(options);
        words.push_back("--");
        words.append_range(program);
        const auto said = at(lap, words);
        expect(fatal(eq(said.status, 0))) << said.out << said.err;
        if (!lap.of(1).terminal) skip(lap.of(1).notes.back().what);
    }
    bool goes_on(int most = 60) const {
        const auto from = counted(log).last;
        return eventually([&] { return counted(log).last > from + 2; }, std::chrono::seconds{most});
    }
    std::string how() const { return "\nTHE LAP" + lap.how_it_stands() + "\nTHE STUDY" + study.how_it_stands(); }
    // What a program finds that is started in the environment of a run.
    std::string finds(const Luban& node, RunId id, std::string_view file) const {
        Words words {"run", "--in", std::to_string(id), "--"};
        words.append_range(agent("does", {"read", std::string{file}}));
        return at(node, words).out;
    }
};

}  // namespace

// There and back, with what its program saved and with its branch; and it is one run, of which each node says where it is.
UTest Move__ARunGoesOnAtAnotherNodeAndComesBack{"Move.ARunGoesOnAtAnotherNodeAndComesBack", clause{"RUN-MOVE"}, [] {
    const Two two;
    two.begins(agent("onward", {luban::plain(two.log.string())}));
    expect(fatal(two.goes_on())) << two.how();
    Words writes {"run", "--in", "1", "--"};
    writes.append_range(agent("does", {"write", "made", "at the lap\n", ";", "git", "add", ".", ";", "git", "commit", "-qm", "second"}));
    expect(fatal(eq(two.at(two.lap, writes).status, 0)));

    const auto went = two.at(two.lap, {"move", "1", "study"});
    expect(fatal(eq(went.status, 0))) << went.err << two.how();
    expect(went.out.contains("run 1 goes on at study, as run 1 there") && went.out.contains("luban move study:1")) << went.out;
    const auto left = two.lap.of(1), came = two.study.of(1);
    expect(left.is_away() && eq(left.away->called, "study") && eq(left.away->run, 1u) && eq(left.state, State::asleep));
    expect(came.came && came.came->settled && eq(came.came->called, "lap") && eq(came.known_as, left.known_as) && came.term > left.term);
    expect(fatal(two.goes_on())) << two.how();
    expect(eq(counted(two.log).wrong, "")) << counted(two.log).wrong;
    expect(two.finds(two.study, 1, "made").contains("at the lap") && !fs::exists(two.work / "made")) << two.how();
    expect(two.lap({"ps"}).out.contains("at study") && two.lap({"show", "1"}).out.contains("study, as run 1 there")) << two.lap({"ps"}).out << two.lap({"show", "1"}).out;
    for (const Words& no : {Words{"wake", "1"}, {"move", "1", "study"}, {"diff", "1"}}) {
        const auto said = two.lap(no);
        expect(ne(said.status, 0) && said.err.contains("study")) << no.front() << ": " << said.out << said.err;
    }

    writes = {"run", "--in", "1", "--"};
    writes.append_range(agent("does", {"add", "made", "and at the study\n"}));
    expect(fatal(eq(two.at(two.study, writes).status, 0)));
    const auto back = two.at(two.lap, {"move", "study:1"});
    expect(fatal(eq(back.status, 0))) << back.err << two.how();
    expect(back.out.contains("run 1 of study goes on here, as run 1")) << back.out;
    expect(fatal(two.goes_on())) << two.how();
    const auto is = two.lap.of(1);
    expect(!is.away && eq(is.state, State::running) && is.term > came.term && two.study.of(1).is_away()) << two.how();
    expect(two.finds(two.lap, 1, "made").contains("and at the study"));
    expect(eq(counted(two.log).wrong, "")) << counted(two.log).wrong;
    // It ends here, and what it changed is taken into the project it began in.
    std::ofstream{two.log.string() + std::string{kEnough}} << ".";
    expect(ended(two.lap, 1));
    expect(eq(two.at(two.lap, {"take", "1", "--yes"}).status, 0) && eq(read(two.work / "made"), "at the lap\nand at the study\n")) << two.at(two.lap, {"take", "1"}).err;
}};

// An agent program goes on with its session, which is its own there: with nobody else's, and from where it was. What it was asked to begin
// with is not said to it again.
UTest Move__AnAgentGoesOnWithItsSession{"Move.AnAgentGoesOnWithItsSession", clause{"RUN-MOVE"}, [] {
    const Two two;
    const auto program = agent("works-on", {"begin with this"});
    const auto known   = "agent = true\nsessions = \"~/.talks/sessions\"\nresume = [\"--restore\", \"${session}\"]\nneeds = { files = [{ at = \"~/.talks\", write = true }] }\n";
    for (const auto* one : {&two.lap, &two.study}) {
        write(one->home.programs() / (luban::called(program.front()) + ".toml"), known);
        fs::create_directories(one->scratch->at / "person/.talks/sessions");
    }
    const Words in = can().held ? Words{"--in", "confined"} : Words{"--branch"};
    two.begins(program, in);
    const auto said = [&](const Luban& node, RunId id) {
        const auto text = two.finds(node, id, "said");
        int        n    = 0;
        std::from_chars(text.data(), text.data() + text.size(), n);
        return n;
    };
    expect(fatal(eventually([&] { return said(two.lap, 1) > 3; }, 30s))) << two.how();
    int last = 0;
    for (int round = 0; round < 2; ++round) {
        const auto went = two.at(two.lap, {"move", "1", "study"});
        expect(fatal(eq(went.status, 0))) << went.err << two.how();
        expect(fatal(eventually([&] { return said(two.study, 1) > last + 3; }, 30s))) << two.how();
        const auto back = two.at(two.lap, {"move", "study:1"});
        expect(fatal(eq(back.status, 0))) << back.err << two.how();
        expect(fatal(eventually([&] { return said(two.lap, 1) > last + 6; }, 30s))) << two.how();
        last = said(two.lap, 1);
    }
    const auto is = two.lap.of(1);
    expect(!is.session.empty() && std::ranges::contains(is.arguments, "--restore") && !std::ranges::contains(is.arguments, "begin with this")) << two.how();
    // One session, in which nothing was done twice; and at the study the person's own directory has none of it, where the run is held.
    const auto lines_of = lines(read(two.lap.scratch->at / "person/.talks/sessions" / is.session));
    int        number   = 0;
    for (const auto& line : lines_of | std::views::drop(1)) expect(eq(Json::parse(line).value("n", 0), ++number));
    if (in.front() == "--in") expect(fs::is_empty(two.study.scratch->at / "person/.talks/sessions"));
}};

// One that has ended there comes home with what it changed, to be taken where its project is.
UTest Move__WhatEndedComesHome{"Move.WhatEndedComesHome", clause{"RUN-MOVE"}, [] {
    const Two two;
    two.begins(agent("onward", {luban::plain(two.log.string())}));
    expect(fatal(two.goes_on()));
    expect(fatal(eq(two.at(two.lap, {"move", "1", "study"}).status, 0))) << two.how();
    Words writes {"run", "--in", "1", "--"};
    writes.append_range(agent("does", {"write", "made", "there\n"}));
    expect(fatal(eq(two.at(two.study, writes).status, 0)));
    std::ofstream{two.log.string() + std::string{kEnough}} << ".";
    expect(ended(two.study, 1) && eventually([&] { return two.study.of(1).waits(); }));
    const auto back = two.at(two.lap, {"move", "study:1"});
    expect(fatal(eq(back.status, 0))) << back.err << two.how();
    expect(eventually([&] { const auto r = two.lap.of(1); return r.state == State::ended && r.waits() && r.ending && r.ending->status == 0; })) << two.how();
    expect(!two.study.of(1).waits() && two.at(two.lap, {"diff", "1"}).out.contains("made"));
    expect(eq(two.at(two.lap, {"take", "1", "--yes"}).status, 0) && eq(read(two.work / "made"), "there\n"));
}};

// What cannot go says why, and runs on as if nobody had asked.
UTest Move__WhatCannotGoRunsOn{"Move.WhatCannotGoRunsOn", clause{"RUN-MOVE"}, [] {
    const Two two {false};
    two.begins(agent("onward", {luban::plain(two.log.string())}));
    const auto no = [&](Words words, std::string_view why) {
        const auto said = two.at(two.lap, std::move(words));
        expect(ne(said.status, 0) && said.err.contains(why)) << why << ": " << said.out << said.err;
    };
    no({"move", "1", "study"}, "is an experiment");
    expect(eq(two.lap({"setup", "--try", "move"}).status, 0));
    no({"move", "1", "study"}, "lets nobody do anything there");
    expect(eq(two.study({"node", "set", "--lets", "domain"}).status, 0));
    no({"move", "1", "study"}, "does not try to move runs");
    expect(ne(two.study({"setup", "--try", "flying"}).status, 0));
    expect(eq(two.study({"setup", "--try", "move"}).status, 0));
    no({"move", "1", "nowhere"}, "is none of the owner's nodes");
    no({"move", "1", "lap"}, "is here already");
    no({"move", "7", "study"}, "is not there");
    // It is held still for a moment by some of these, and goes on.
    expect(fatal(two.goes_on())) << two.how();
    std::ofstream{two.log.string() + ".busy"} << ".";
    no({"move", "1", "study"}, "in the middle of something");
    expect(fatal(two.goes_on())) << two.how();
    expect(two.study.runs(true).empty() && !two.lap.of(1).away) << two.how();
    // The files themselves stay where they are, and what works on them.
    Words words {"run", "--detach", "--"};
    words.append_range(agent("count", {(two.lap.here / "counter").string()}));
    expect(fatal(eq(two.at(two.lap, words).status, 0)));
    no({"move", "2", "study"}, "works on the original files");
    expect(eq(counted(two.log).wrong, "")) << counted(two.log).wrong;
}};

// Whatever of luban ends while a run is on its way, at either node and whenever: it goes on at one of the two, from where it was.
UTest Move__NothingThatEndsMeanwhileMakesTwo{"Move.NothingThatEndsMeanwhileMakesTwo", clause{"RUN-MOVE"}, [] {
    const Two two;
    two.begins(agent("onward", {luban::plain(two.log.string())}));
    expect(fatal(two.goes_on())) << two.how();
    std::mt19937 random {20270101};
    const auto where = [&]() -> const Luban* {
        for (const auto* one : {&two.lap, &two.study})
            if (const auto all = one->runs(false); std::ranges::any_of(all | std::views::values, [](const auto& r) { return r.state == State::running && !r.away; })) return one;
        return nullptr;
    };
    for (int round = 0; round < 8; ++round, std::this_thread::sleep_for(3s)) {    // one that ends too often is not started again
        const auto* from = where();
        expect(fatal(from != nullptr)) << "round " << round << two.how();
        const auto* to = from == &two.lap ? &two.study : &two.lap;
        auto how = from->how({"move", "1", to == &two.lap ? "lap" : "study"});
        how.in = how.out = how.err = stdio::null;
        auto asked = process::spawn(how);
        expect(fatal(asked.has_value()));
        std::this_thread::sleep_for(std::chrono::milliseconds{random() % 1500});
        const std::string_view service = random() % 3 == 0 ? "bus" : "runs";
        const auto* whose = random() % 2 == 0 ? from : to;
        if (const auto number = whose->service(service)) end_abruptly(std::to_string(number));
        static_cast<void>(asked->wait_for(120s));
        expect(fatal(two.goes_on(120))) << "round " << round << ": " << service << " of " << (whose == from ? "the one it leaves" : "the one it goes to") << two.how();
        expect(fatal(eq(counted(two.log).wrong, ""))) << "round " << round << ": " << counted(two.log).wrong;
        expect(fatal(eventually([&] {
            int here = 0;
            for (const auto* one : {&two.lap, &two.study})
                for (const auto& r : one->runs(false) | std::views::values) here += r.state == State::running && !r.away && (!r.came || r.came->settled);
            return here == 1;
        }, 60s))) << "round " << round << two.how();
    }
}};

// It was settled that it goes on there, and that word was lost. It holds also where the run was stopped here since: whoever asks is told so.
UTest Move__WhatWasSettledHoldsWhereTheWordWasLost{"Move.WhatWasSettledHoldsWhereTheWordWasLost", clause{"RUN-MOVE"}, [] {
    const Two two;
    two.begins(agent("onward", {luban::plain(two.log.string())}));
    expect(fatal(two.goes_on())) << two.how();
    expect(fatal(eq(two.at(two.lap, {"move", "1", "study"}).status, 0))) << two.how();
    expect(fatal(two.goes_on())) << two.how();
    // As the two stand where the study was to begin it and heard nothing: it sleeps there, and may not begin by itself.
    expect(fatal(eq(two.study({"sleep", "1"}).status, 0))) << two.how();
    const auto way = two.study.of(1).came->way;
    expect(fatal(eq(two.lap({"stop", "1"}).status, 0))) << two.how();
    const auto changed = [&](const Luban& node, const std::function<void(Json&)>& how) {
        // Once nothing of it is looked at any more, and so nobody writes it but this.
        expect(fatal(eventually([&] { return !node.of(1).uncounted; }, 30s))) << two.how();
        node.end_services();
        auto record = Json::parse(read(node.home.record(1)));
        how(record);
        write(node.home.record(1), record.dump());
    };
    changed(two.study, [](Json& r) { r["came"].erase("settled"); });
    // Told from here it cannot be: the study has to ask.
    changed(two.lap, [&](Json& r) { r["owed"] = Json::array({Json{{"node", "nobody"}, {"way", way}, {"goes", true}}}); });
    for (const auto* one : {&two.lap, &two.study}) static_cast<void>((*one)({"ps"}));
    expect(fatal(two.goes_on())) << two.how();
    const auto is = two.study.of(1);
    expect(is.came && is.came->settled && eq(counted(two.log).wrong, "")) << counted(two.log).wrong << two.how();
}};

// Again and again: no number is written twice or left out, and what is kept of all of it does not grow.
UTest Move__ItMovesAgainAndAgain{"Move.ItMovesAgainAndAgain", clause{"RUN-MOVE"}, [] {
    const auto wanted = mcpplibs::os::env::get("LUBAN_E2E_MOVES");
    const int  times  = wanted ? std::stoi(*wanted) : 20;
    const Two  two;
    two.begins(agent("onward", {luban::plain(two.log.string())}));
    expect(fatal(two.goes_on())) << two.how();
    const auto began = std::chrono::steady_clock::now();
    for (int i = 0; i < times; ++i) {
        const auto said = two.at(two.lap, i % 2 == 0 ? Words{"move", "1", "study"} : Words{"move", "study:1"});
        expect(fatal(eq(said.status, 0))) << "move " << i << ": " << said.err << two.how();
        // Whoever fetches one goes when the other has heard that it goes on here.
        if (i % 2 != 0) expect(two.study.of(1).owed.empty()) << "move " << i << two.how();
        expect(fatal(two.goes_on())) << "move " << i << two.how();
        if (i % 50 == 49) expect(fatal(eq(counted(two.log).wrong, ""))) << "move " << i << ": " << counted(two.log).wrong;
    }
    expect(eq(counted(two.log).wrong, "")) << counted(two.log).wrong;
    expect(eq(two.lap.runs(true).size(), 1uz) && eq(two.study.runs(true).size(), 1uz));
    // The one it left hears that it goes on there a moment after whoever asked for it does.
    for (const auto* one : {&two.lap, &two.study}) expect(eventually([&] { return !fs::exists(one->home.run(1) / "moving") && one->of(1).owed.empty(); }, 10s)) << two.how();
    std::println("{} moves, {:.2f} s each", times, std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count() / times);
}};

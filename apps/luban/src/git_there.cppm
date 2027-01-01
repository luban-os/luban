// luban.cli.git_there: `luban __git`, git where a run worked. The manager of runs starts it for whoever asks, with their
// streams, in an environment that is the run's, only to be read; what may be asked there is luban.changes.git's to say.
export module luban.cli.git_there;

import std;

export namespace luban {

// `<run> <began|now> <directory> <git's words>`: git, started where a run worked, with this program's streams.
int git_of_a_run(const std::vector<std::string>& words);

}  // namespace luban

module :private;

import luban.ipc.client;
import luban.changes.branches;
import luban.changes.git;
import luban.home;
import luban.ipc.streams;
import luban.provision.places;
import luban.environment.project;
import luban.run.record;
import luban.provision.variables;
import luban.subos.core;
import luban.subos.core.path;
import luban.xbus.node;
import openkal.types;
import mcpplibs.os.env;
import mcpplibs.os.interrupt;

namespace luban {

namespace os = mcpplibs::os;

int git_of_a_run(const std::vector<std::string>& words) {
    RunId run = 0;
    if (words.size() < 4 || std::from_chars(words[0].data(), words[0].data() + words[0].size(), run).ec != std::errc{}) return 2;
    const auto when = words[1] == "began" ? When::began : When::now;
    // A look is started by the manager of runs, which knows what else looks and what the run may use: it is asked for one,
    // from in a run or by a person, with their streams, and says to the one it starts what it has (kLook).
    const auto turn = os::env::get(kLook);
    if (auto marked = Outside::of_this_run(); marked || !turn) {
        const bool in_a_run = marked.has_value();
        auto       outside  = in_a_run ? std::move(*marked) : Outside::here();
        if (!outside) return say("git was not started", outside.error()), kFailed;
        std::vector<std::string> rest {words.begin() + 1, words.end()};
        Json ask {{"run", run}, {"words", rest}};
        if (!in_a_run) ask["variables"] = os::env::variables();
        if (const auto protocol = os::env::get("GIT_PROTOCOL")) ask["protocol"] = *protocol;
        const auto said = outside->ask("git", ask, Lent{}.handles(), nullptr, kLong);
        if (!said) return say("git was not started", said.error()), kFailed;
        return said->value("status", kFailed);
    }
    // Any program in a run may ask for this, with whatever words.
    if (!is_asked_there(when, std::span{words}.subspan(3))) return say("git was not started", {{"these words", "are none that are asked where a run worked", {}}}), kFailed;
    // Whoever asked for this may ask it to end, and does when they end (luban.service.runs.manager).
    const auto asked = os::interrupt::token();
    const auto home = Home::of_this_person();
    if (!home) return kFailed;
    auto outside = Outside::manager(*home);
    if (!outside) return say("git was not started", outside.error()), kFailed;
    const auto of = subject(*outside, run);
    if (!of) return say("git was not started", of.error()), kFailed;
    const Room room(home->taking(run));
    const auto places = places_to_read(*home, *outside, of->record, when == When::began, room.at());
    if (!places) return say("git was not started", places.error()), kFailed;
    // In a directory of the run's own branches, itself and through no link: a link would lead to whatever its name says here.
    const auto is_its_own = std::ranges::any_of(of->record.branches, [&](const Branch& b) {
        const auto rest = subos::below(words[2], b.at);
        const auto held = std::ranges::find(places->held, b.at, &Places::Held::at);
        return rest && held != places->held.end() && beneath(held->directory, rest->empty() ? "." : *rest).valid();
    });
    if (!is_its_own) return say("git was not started", {{words[2], std::format("is no directory on a branch of run {}", run), {}}}), kFailed;

    Problems notes;
    auto environment = to_read(of->record);
    std::uint64_t share = 0;
    std::from_chars(turn->data(), turn->data() + turn->size(), share);
    if (share > 0 && environment.limits.memory_bytes) environment.limits.memory_bytes = share;
    as_it_is_now(environment, *places);
    auto opened = open_in(environment, *places, notes);
    if (!opened) return say("git was not started", opened.error()), kFailed;
    const auto program = os::env::find_executable("git");
    if (!program) return kNotFound;
    std::vector<std::string> arguments {"git"};
    // It goes there itself where names lead there. What is called git may be an image that starts the one there is (xlings'), and an image
    // takes itself to be in the first directory it is given, which one that is on the branch alone cannot be.
    if (opened->running.plan().view) arguments.append_range(std::vector<std::string>{"-C", words[2]});
    arguments.append_range(kGit);
    arguments.append_range(words | std::views::drop(3));
    // Whoever asked for the other side names the repository last; it is the one this starts in. What was put away with `git stash`
    // has no name of its own but for the last one: git gives a commit it is asked for by its number.
    if (words[3] == "upload-pack") {
        arguments.back() = ".";
        arguments.insert(arguments.end() - 2, {"-c", "uploadpack.allowAnySHA1InWant=true"});
    }
    auto variables = os::env::variables();
    std::erase_if(variables, [](const std::string& v) { return v.starts_with(std::format("{}=", kLook)); });
    if (environment.finds == subos::Finds::given) variables = told(*home, of->record, std::move(variables), notes);
    for (const auto& [name, value] : kGitAsked) variables.push_back(std::format("{}={}", name, value));
    if (asked.stop_requested()) return kFailed;
    const auto start = [&] { return opened->running.start({.path = plain(program->string()), .arguments = arguments, .variables = variables, .work = words[2]}); };
    auto unit = start();
    // Where a run finds everything there is, git has no network where that can be cut by itself. A system that cuts it only of what is held
    // to its places cannot, and git looks as the run itself would.
    if (!unit && unit.error().cause == subos::Cause::unsupported && environment.finds == subos::Finds::all && environment.network == subos::Network::none) {
        environment.network = subos::Network::all;
        opened = open_in(environment, *places, notes);
        if (!opened) return say("git was not started", opened.error()), kFailed;
        unit = start();
    }
    if (!unit) return say("git was not started", {{"git", unit.error().what, {}}}), kNotStarted;
    // Asked to end, it ends the unit git runs in, with all that git started there.
    const std::stop_callback end {asked, [&] { static_cast<void>(unit->stop()); }};
    // By this name the manager holds it still with its run.
    static_cast<void>(outside->node()->offer(std::format("look/{}", run), {}, [held = *unit](xbus::Call call) mutable {
        answer_call(call, answered(call.body(), [&](const Json& with) -> Answer {
            static_cast<void>(with.value("do", std::string{}) == "pause" ? held.pause() : held.resume());
            return nothing();
        }));
    }));
    // One that was paused before it could be told.
    if (const auto now = subject(*outside, run); now && now->record.state == State::paused) static_cast<void>(unit->pause());
    const auto ended = unit->wait();
    static_cast<void>(unit->stop());    // whatever it left
    return ended && ended->how == subos::Exit::How::returned ? ended->status : kFailed;
}

}  // namespace luban

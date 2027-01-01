// luban.service.windows: the windows of runs that have them in memory (`windows = "virtual"`), and who is at them: whoever started the
// run, or an agent it was given to. Nothing of it is on anybody's screen, and nobody's keyboard, pointer or clipboard is in it, but for as
// long as a person has them upon a desktop of theirs (`attach`): they are in memory again when that ends, and the program goes on.
// It answers a program that asks for a file as well (`desktop/pick`): by whoever is at such windows, or by this system's own
// chooser, which a person sees. It is asked by the manager alone, which has judged by then, and ends when no program has one.
export module luban.service.windows;

import std;
import luban.home;
import luban.ipc.service;

export namespace luban {

std::expected<void, std::string> serve_windows(const Home& home, Over& over);

}  // namespace luban

module :private;

import luban.ipc.ends;
import luban.environment.devices;
import luban.windows;
import luban.xbus.node;
import openhal.client.displays;
import openkal.stream;
import openkal.types;
import osal.far.away;
import osal.headless;
import osal.server;

namespace luban {

namespace {

using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;
namespace display = openhal::display;
namespace link = openhal::link;

constexpr auto kIdle = 5s;
constexpr auto kChoosing = 30min;
// What is drawn is held here, and so outside of what a run's own memory is limited to: this many programs of one run, with 64 MiB of
// pictures each, and as many questions for a file. Of questions a person sees on their screen, fewer.
constexpr std::size_t   kPrograms = 16, kQuestions = 16, kChoosers = 4;
constexpr std::uint64_t kMostPixels = 1u << 24;

// The windows of one program, until it has gone.
struct Program {
    RunId                                  run { 0 };
    std::uint32_t                          number { 0 };    // among all that came
    std::string                            confined;        // the environment that holds it; empty: none does
    osal::Headless                         at { { .most_pixels = kMostPixels } };
    std::map<std::uint32_t, std::uint32_t> numbers;    // of its surfaces, as they are told: each window of a run has one of its own
    std::shared_ptr<osal::Showing>         showing;
    // The person who has them upon a desktop, and where: one at a time, whoever came last.
    std::shared_ptr<osal::far::Way>        way;
    std::string                            by, where;
};

// A program asks for a file, and waits.
struct Asking {
    RunId                    run { 0 };
    Json                     asked;
    std::vector<std::string> names;
    Handles                  files;
    bool                     answered { false };
};

struct Window {
    std::shared_ptr<Program> program;
    std::uint32_t            surface { 0 }, number { 0 };
    osal::Headless::Window   is;
};

bool written(kal_stream to, std::span<const std::byte> bytes) {
    while (!bytes.empty()) {
        const auto n = kal_stream_write(to, bytes.data(), bytes.size());
        if (n <= 0) return false;
        bytes = bytes.subspan(static_cast<std::size_t>(n));
    }
    return true;
}

class Windows {
public:
    explicit Windows(const Home& home) : home_(home) {}

    bool idle() const {
        const std::scoped_lock held{lock_};
        return programs_.empty();
    }

    // A program's connection: it has its windows here until it goes.
    Answer give(const Json& with, Handles connection) {
        if (connection.size() != 1) return refused("windows", "are given over one connection, which did not come");
        auto one = std::make_shared<Program>();
        one->run      = with.value("run", RunId{0});
        one->confined = with.value("confined", std::string{});
        one->showing  = std::make_shared<osal::Showing>([this, is = std::weak_ptr{one}](std::string_view) {
            if (const auto it = is.lock()) back_in_memory(*it);
        });
        {
            const std::scoped_lock held{lock_};
            if (std::ranges::count(programs_, one->run, &Program::run) >= std::ptrdiff_t{kPrograms})
                return refused("windows", std::format("are had by {} programs of run {}, which is the most", kPrograms, one->run));
            one->number = ++came_;
            programs_.push_back(one);
        }
        std::thread([this, one, end = std::make_shared<link::End>(static_cast<std::uintptr_t>(connection.front().release()))] {
            static_cast<void>(osal::serve(end, one->at.stage(), {.confined = one->confined, .showing = one->showing}));
            const std::scoped_lock held{lock_};
            one->way.reset();
            std::erase(programs_, one);
        }).detach();
        return nothing();
    }

    // What is seen of the windows of a run, and what is done with them.
    Answer use(const Json& with, Handles handles) {
        const auto run  = with.value("run", RunId{0});
        const auto does = with.value("do", std::string{"list"});
        if (does == "list") return list(run);
        if (does == "choose") return choose(run, with, std::move(handles));
        if (does == "programs") return programs(run);
        if (does == "attach") return attach(run, with, std::move(handles));
        const auto all = windows(run);
        const auto one = std::ranges::find(all, with.value("window", all.empty() ? 0u : all.back().number), &Window::number);
        const auto of  = std::format("run {}", run);
        if (all.empty() && attached(run)) return refused("its windows", "are on a person's desktop now, and nobody else is at them", std::format("luban windows {}", run));
        if (one == all.end()) return refused(of, all.empty() ? "has no window now" : std::format("has no window {}", with.value("window", 0u)), std::format("luban windows {}", run));
        auto&      at = one->program->at;
        const auto s  = one->surface;
        const auto x = with.value("x", 0.), y = with.value("y", 0.);
        const auto text = with.value("text", std::string{});
        bool       done = false;
        if (does == "see") return see(at, s, handles);
        if (does == "point") done = at.points(s, x, y);
        else if (does == "click") {
            const auto button = with.value("button", std::string{"left"});
            done = at.clicks(s, x, y, button == "right" ? opensal::button::right : button == "middle" ? opensal::button::middle : opensal::button::left, std::clamp(with.value("times", 1), 1, 3));
        } else if (does == "scroll") done = at.turns(s, x, y, with.value("right", 0), with.value("down", 0));
        else if (does == "type") done = at.writes(s, text);
        else if (does == "press") done = at.strikes(s, text);
        else if (does == "resize") done = at.resizes(s, with.value("width", 0u), with.value("height", 0u));
        else if (does == "close") done = at.closes(s);
        else if (does == "copy") at.copies(text), done = true;
        else if (does == "paste") return Json{{"text", at.pastes().value_or("")}};
        else return refused("windows", std::format("nothing is done with them that is called `{}`", does));
        if (!done) return refused(std::format("window {}", one->number), does == "press" ? std::format("has no key for `{}`", text) : "does not take that now");
        return nothing();
    }

    // The files somebody chooses, each a handle.
    Answer pick(const Json& with, const std::function<bool()>& gone, Handles& out) {
        return with.value("virtual", false) ? wait_for_a_choice(with, gone, out) : by_the_systems_own(with, gone, out);
    }

private:
    // Those of a run that are in memory, in the order they came: nothing here sees or uses one that a person has upon a desktop.
    std::vector<Window> windows(RunId run) {
        const std::scoped_lock held{lock_};
        std::vector<Window> out;
        for (const auto& p : programs_)
            if (p->run == run && !p->way)
                for (auto& w : p->at.windows()) {
                    const auto [it, fresh] = p->numbers.try_emplace(w.surface, 0);
                    if (fresh) it->second = ++last_[run];
                    out.push_back({p, w.surface, it->second, std::move(w)});
                }
        std::ranges::sort(out, {}, &Window::number);
        return out;
    }

    bool attached(RunId run) {
        const std::scoped_lock held{lock_};
        return std::ranges::any_of(programs_, [&](const auto& p) { return p->run == run && p->way; });
    }

    // Whose windows can be attached to, and who has them now.
    Answer programs(RunId run) {
        Json out {{"programs", Json::array()}};
        const std::scoped_lock held{lock_};
        for (const auto& p : programs_)
            if (p->run == run) out["programs"].push_back({{"program", p->number}, {"confined", p->confined}, {"by", p->by}, {"where", p->where}});
        return out;
    }

    // The windows of a program go to whoever has the other end of this connection, until that ends, somebody else comes or the program has
    // gone. Whoever had them before has them no more: their connection ends, and who has them now is said (`programs`).
    Answer attach(RunId run, const Json& with, Handles connection) {
        const auto to = given_end(std::move(connection));
        if (!to) return refused("windows", "are attached to over one connection, which did not come");
        const auto way = way_over(side_of(to));
        std::shared_ptr<Program>        one;
        std::shared_ptr<osal::far::Way> before;
        std::string                     by = with.value("by", std::string{}), where = with.value("where", std::string{});
        {
            const std::scoped_lock held{lock_};
            const auto it = std::ranges::find_if(programs_, [&](const auto& p) { return p->run == run && p->number == with.value("program", 0u); });
            if (it == programs_.end()) return refused("the program", "has gone");
            one    = *it;
            before = std::exchange(one->way, way);
            std::swap(one->by, by), std::swap(one->where, where);
        }
        if (const auto shown = one->showing->upon(osal::far::away(way)); !shown) {
            way->shut();
            const std::scoped_lock held{lock_};
            if (one->way == way) one->way = std::move(before), one->by = std::move(by), one->where = std::move(where);
            return refused("its windows", std::format("cannot be shown there: {}", shown.error()));
        }
        return nothing();    // the stream before this one ends with the last who has it
    }

    // Whoever had them is gone. On the thread that serves the program.
    void back_in_memory(Program& one) {
        if (one.showing->is()) return;    // somebody else has them already
        {
            const std::scoped_lock held{lock_};
            one.way.reset(), one.by.clear(), one.where.clear();
        }
        static_cast<void>(one.showing->upon(one.at.stage()));
    }

    Answer list(RunId run) {
        Json out {{"windows", Json::array()}, {"asks", Json::array()}};
        for (const auto& w : windows(run)) out["windows"].push_back({{"window", w.number}, {"title", w.is.title}, {"width", w.is.width}, {"height", w.is.height}, {"frames", w.is.frames}});
        const std::scoped_lock held{lock_};
        for (const auto& p : programs_)
            if (p->run == run && p->way) out["attached"].push_back(p->where);
        for (const auto& [number, one] : asking_)
            if (one->run == run) out["asks"].push_back({{"ask", number}, {"what", one->asked.value("what", std::string{"file"})}, {"title", one->asked.value("title", std::string{})}, {"name", one->asked.value("name", std::string{})}});
        return out;
    }

    // A picture of it as PNG, into the stream that came with the question. What was done a moment before is drawn first: it is looked at
    // once nothing more is drawn for a while.
    Answer see(osal::Headless& at, std::uint32_t surface, const Handles& into) {
        auto seen = at.sees(surface);
        for (const auto until = Clock::now() + 1s; seen && Clock::now() < until;) {
            const auto before = seen->frames;
            std::this_thread::sleep_for(80ms);
            seen = at.sees(surface);
            if (seen && seen->frames == before && before != 0) break;
        }
        if (!seen || seen->frames == 0) return refused("the window", "has not been drawn yet");
        if (into.size() != 1) return refused("the picture", "has nowhere to go: the question came without a file");
        if (!written(kal_stream{static_cast<std::uintptr_t>(into.front().value())}, osal::png(*seen))) return refused("the picture", "cannot be written there");
        return Json{{"width", seen->width}, {"height", seen->height}, {"frames", seen->frames}};
    }

    Answer choose(RunId run, const Json& with, Handles files) {
        const std::scoped_lock held{lock_};
        const auto it = std::ranges::find_if(asking_, [&](const auto& one) { return one.second->run == run && (!with.contains("ask") || with["ask"] == one.first); });
        if (it == asking_.end()) return refused(std::format("run {}", run), "asks for no file now", std::format("luban windows {}", run));
        it->second->names    = with.value("names", std::vector<std::string>{});
        it->second->files    = std::move(files);
        it->second->answered = true;
        changed_.notify_all();
        return nothing();
    }

    Answer wait_for_a_choice(const Json& with, const std::function<bool()>& gone, Handles& out) {
        const auto one = std::make_shared<Asking>(Asking{.run = with.value("run", RunId{0}), .asked = with});
        std::unique_lock held{lock_};
        if (std::ranges::count(asking_ | std::views::values, one->run, &Asking::run) >= std::ptrdiff_t{kQuestions})
            return refused("a file", std::format("is asked for {} times by run {}, which is the most", kQuestions, one->run));
        const auto number = ++asks_;
        asking_.emplace(number, one);
        for (const auto until = Clock::now() + kChoosing; !one->answered && !gone() && Clock::now() < until;) changed_.wait_for(held, 200ms);
        asking_.erase(number);
        out = std::move(one->files);
        return Json{{"names", one->names}};
    }

    // A provider of this system's desktop has it alone, for this question. The person is told first who asks: the rest is the program's
    // words, and a name it proposes is no place.
    Answer by_the_systems_own(const Json& with, const std::function<bool()>& gone, Handles& out) {
        const auto run = with.value("run", RunId{0});
        {
            const std::scoped_lock held{lock_};
            if (choosers_.count(run) >= kChoosers) return refused("a file", std::format("is asked for {} times by run {}, which is the most", kChoosers, run));
            choosers_.insert(run);
        }
        const std::unique_ptr<void, std::function<void(void*)>> asked {this, [this, run](void*) {
            const std::scoped_lock held{lock_};
            choosers_.erase(choosers_.find(run));
        }};
        const auto provider = provider_of("display", home_.person_home);
        if (!provider) return std::unexpected(Problems{provider.error()});
        const std::array<std::string, 1> words {"--parts=pick,hosted"};
        const auto to = link::reach("OPENHAL_DISPLAY", "openhal-display", words, *provider).and_then([](link::Provider p) { return openhal::client::Displays::at(std::move(p)); });
        if (!to) return refused("the chooser", to.error());
        const auto what = with.value("what", std::string{"file"});
        const auto whose = std::format("{}, run {}", with.value("environment", std::string{}), run);
        const auto title = with.value("title", std::string{});
        const auto name  = with.value("name", std::string{});
        constexpr std::uint64_t kThis = 1;
        (*to)->say(display::Pick{.number = kThis, .display = 0, .what = what == "files" ? display::What::files : what == "directory" ? display::What::directory : what == "save" ? display::What::save : display::What::file,
                                 .title = title.empty() ? whose : std::format("{}: {}", whose, in_short(title, 200)), .name = name.substr(name.find_last_of("/\\") + 1), .endings = with.value("endings", std::vector<std::string>{})});
        std::vector<std::string> names;
        for (const auto until = Clock::now() + kChoosing; !gone() && Clock::now() < until;) {
            std::vector<link::Held> handles;
            const auto said = (*to)->wait(200ms, &handles);
            if (!said && (*to)->over()) return refused("the chooser", "has gone");
            const auto* const files = said ? std::get_if<display::Files>(&*said) : nullptr;
            if (!files || files->number != kThis) continue;
            names.append_range(files->names);
            for (auto& h : handles) {
                const auto given = h.release();
                out.emplace_back(static_cast<std::intptr_t>(given.h), given.kind);
            }
            if (!files->more) break;
        }
        return Json{{"names", names}};
    }

    const Home&                                      home_;
    mutable std::mutex                               lock_;
    std::condition_variable                          changed_;
    std::vector<std::shared_ptr<Program>>            programs_;
    std::map<RunId, std::uint32_t>                   last_;
    std::map<std::uint32_t, std::shared_ptr<Asking>> asking_;
    std::multiset<RunId>                             choosers_;    // this system's own that a person sees now
    std::uint32_t                                    asks_ { 0 }, came_ { 0 };
};

}  // namespace

std::expected<void, std::string> serve_windows(const Home& home, Over& over) {
    auto met = xbus::Node::connect({.name = "luban-windows", .router = name_in(home.bus()), .patient = true});
    if (!met) return std::unexpected(met.error());
    const auto node = std::move(*met);
    Windows    all {home};
    std::atomic<Clock::rep> last {Clock::now().time_since_epoch().count()};
    std::atomic<int>        answering {0};
    // Each on a thread of its own: a file is chosen in a person's time.
    const auto offer = [&](std::string_view name, std::function<Answer(const Json&, xbus::Call&, Handles&)> answer) {
        static_cast<void>(node->offer(std::format("windows/{}", name), {}, [&last, &answering, answer = std::move(answer)](xbus::Call call) {
            ++answering;
            std::thread([&last, &answering, answer, call = std::move(call)]() mutable {
                Handles    out;
                const auto said = answered(call.body(), [&](const Json& with) { return answer(with, call, out); });
                answer_call(call, said, std::move(out));
                last = Clock::now().time_since_epoch().count();
                --answering;
            }).detach();
        }));
    };
    offer("give", [&](const Json& with, xbus::Call& call, Handles&) { return all.give(with, call.take_handles()); });
    offer("use", [&](const Json& with, xbus::Call& call, Handles&) { return all.use(with, call.take_handles()); });
    offer("pick", [&](const Json& with, xbus::Call& call, Handles& out) { return all.pick(with, [&] { return call.cancelled(); }, out); });
    offer("hello", [](const Json&, xbus::Call&, Handles&) -> Answer { return nothing(); });
    for (auto seen = Clock::now(); Clock::now() - seen < kIdle && !over.within(200ms);)
        if (!all.idle() || answering > 0 || Clock::now().time_since_epoch().count() - last < std::chrono::duration_cast<Clock::duration>(kIdle).count()) seen = Clock::now();
    node->close();
    return {};
}

}  // namespace luban

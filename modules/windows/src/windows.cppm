// luban.windows: a program of a run whose windows are shown to a person who is not where it runs, or who was not there when it began. The
// program says to whoever has its windows what it draws, and that goes over a stream of bytes, on this computer or to another (osal.far):
// one end of it is with the service that has the windows of runs, the other here, upon the desktop of whoever asks.
export module luban.windows;

import std;
export import luban.ipc.relay;
export import osal.far.line;

export namespace luban {

// A stream as osal has one. It is over once either end is, and nothing is read or written after `shut`.
std::shared_ptr<osal::far::Way> way_over(Side side);

// One program's windows upon this desktop, until it has gone, nobody shows windows here any more, or `end`. Where its stream breaks they stay,
// grey, for as long as is said, and are the program's again with the next stream.
class Shown {
public:
    // `whose`: who the program is of, as the desktop says beside its title; empty: it is as any of the person's. `person`: their home directory.
    static std::expected<std::unique_ptr<Shown>, std::string> here(const std::string& whose, const std::string& person, std::chrono::nanoseconds stays);
    ~Shown();
    Shown(const Shown&)            = delete;
    Shown& operator=(const Shown&) = delete;

    void take(Side side);
    bool broken() const;    // since `take`
    bool over() const;
    std::string why() const;    // it is, where that is no word of the program's or of the person's
    void end();

private:
    struct State;
    explicit Shown(std::unique_ptr<State> state);
    std::unique_ptr<State> state_;
};

}  // namespace luban

module :private;

import luban.environment.devices;
import luban.home.devices;
import mcpplibs.os.channel;
import mcpplibs.os.env;
import mcpplibs.os.process;
import openkal.conn;
import openkal.types;
import osal.far.relay;

namespace luban {

namespace {

namespace os   = mcpplibs::os;
namespace link = osal::far::link;
using namespace std::chrono_literals;

// Whoever shows windows upon this desktop, started for this alone; in a run, whoever shows those of the run.
std::expected<link::Provider, std::string> desktop(const std::string& whose, const std::string& person) {
    constexpr std::string_view kAtAName = "local:";
    if (const auto named = os::env::get(device(kWindows)->variable); named && named->starts_with(kAtAName))
        return link::meet(std::string_view{*named}.substr(kAtAName.size())).transform([](auto end) { return link::Provider{std::move(end), nullptr}; });
    const auto by = providing(kWindows, {}, whose, person);
    if (!by) return std::unexpected(by.error().what);
    kal_conn mine {}, theirs {};
    if (kal_conn_pair(kal::conn::messages_with_handles.bits, &mine, &theirs) != kal_ok) return std::unexpected("no connection can be made");
    auto       end   = std::make_shared<link::End>(mine.h);
    const auto given = os::channel::endpoint::adopt(theirs.h);
    os::process::spawn_options how {.program = by->program, .args = by->arguments, .env = by->variables};
    if (!by->named.empty()) how.argv0 = by->named;
    how.input_channel  = &given;
    how.out            = os::process::stdio::null;
    how.err            = os::process::stdio::null;
    how.own_unit       = true;    // Ctrl-C is for this program, which ends it
    how.bound_lifetime = true;
    auto started = os::process::process::spawn(how);
    if (!started) return std::unexpected(std::format("{} cannot be started: {}", by->program, started.error().message()));
    const auto lets_go = [](os::process::process* program) {
        program->wait_for(1s);
        delete program;
    };
    return link::Provider{std::move(end), std::shared_ptr<os::process::process>(new os::process::process(std::move(*started)), lets_go)};
}

class Way final : public osal::far::Way {
public:
    explicit Way(Side side) : side_(std::move(side)) {}
    ~Way() override { shut(); }
    bool send(std::span<const std::byte> bytes) override { return !over_ && side_.write({reinterpret_cast<const char*>(bytes.data()), bytes.size()}); }
    std::size_t receive(std::span<std::byte> into) override {
        while (left_.empty()) {
            if (over_) return 0;
            auto piece = side_.read(100ms);
            if (piece && piece->empty()) return 0;
            if (piece) left_ = std::move(*piece), at_ = 0;
        }
        const auto n = std::min(into.size(), left_.size() - at_);
        std::ranges::copy(std::as_bytes(std::span{left_}).subspan(at_, n), into.begin());
        if ((at_ += n) == left_.size()) left_.clear();
        return n;
    }
    void shut() override {
        if (!over_.exchange(true)) side_.finish();
    }

private:
    Side              side_;
    std::string       left_;    // of what was read, for whoever receives
    std::size_t       at_ { 0 };
    std::atomic<bool> over_ { false };
};

}  // namespace

std::shared_ptr<osal::far::Way> way_over(Side side) { return std::make_shared<Way>(std::move(side)); }

struct Shown::State {
    std::atomic<bool>                 broken { false }, over { false };
    std::unique_ptr<osal::far::Relay> relay;
    osal::far::Relay::Ended           how { osal::far::Relay::Ended::asked };
    std::thread                       runs;
};

Shown::Shown(std::unique_ptr<State> state) : state_(std::move(state)) {
    state_->runs = std::thread([s = state_.get()] { s->how = s->relay->run(), s->over = true; });
}
Shown::~Shown() {
    end();
    state_->runs.join();
}

std::expected<std::unique_ptr<Shown>, std::string> Shown::here(const std::string& whose, const std::string& person, std::chrono::nanoseconds stays) {
    auto surfaces = desktop(whose, person);
    if (!surfaces) return std::unexpected(surfaces.error());
    auto state = std::make_unique<State>();
    auto relay = osal::far::Relay::upon(std::move(*surfaces), {.keeps = stays, .broken = [s = state.get()](std::string_view) { s->broken = true; }});
    if (!relay) return std::unexpected(relay.error());
    state->relay = std::move(*relay);
    return std::unique_ptr<Shown>(new Shown(std::move(state)));
}

void Shown::take(Side side) {
    state_->broken = false;
    state_->relay->take(way_over(std::move(side)));
}
bool Shown::broken() const { return state_->broken; }
bool Shown::over() const { return state_->over; }
std::string Shown::why() const {
    using enum osal::far::Relay::Ended;
    return state_->over && (state_->how == wrong || state_->how == surfaces) ? state_->relay->why() : std::string{};
}
void Shown::end() { state_->relay->end(); }

}  // namespace luban

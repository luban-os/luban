// luban.run.door: a run's door as the luban in its machine reaches it. The control port carries one connection of the
// bus at a time, in pieces (luban.run.wire), from its first piece to the empty one that says it is gone; on this side
// it is a connection to the name the run was given.
export module luban.run.door;

import std;

export namespace luban::run {

class Door {
public:
    // `directory`: the run's, which holds the name. `tell`: a piece for the machine.
    Door(std::filesystem::path directory, std::function<void(std::string)> tell);
    ~Door();
    Door(const Door&)            = delete;
    Door& operator=(const Door&) = delete;
    // What the control port said; it is not waited on.
    void hear(std::string_view bytes);

private:
    struct State;
    std::unique_ptr<State> state_;
};

}  // namespace luban::run

module :private;

import luban.run.home;
import luban.run.wire;
import openkal.conn;
import openkal.fs;
import openkal.types;

namespace luban::run {

namespace {

namespace fs = std::filesystem;

std::optional<kal_conn> reach(const fs::path& directory) {
    const auto text = directory.string();
    const auto name = kal::fs::locate(text.data(), text.size());
    kal_dir in {};
    if (name.base.h == 0 || kal_fs_open_dir(name.base, text.data() + name.rest, text.size() - name.rest, &in) != kal_ok) return std::nullopt;
    const kal_place at {sizeof(kal_place), in, kName.data(), kName.size(), nullptr};
    kal_conn out {};
    const int e = kal_conn_open(kal::conn::messages_with_handles.bits, &at, &out);
    kal::fs::close(in);
    return e == kal_ok ? std::optional{out} : std::nullopt;
}

}  // namespace

struct Door::State {
    void pass() {
        Frames frames;
        for (;;) {
            std::string bytes;
            {
                std::unique_lock held{lock};
                changed.wait(held, [&] { return over || !heard.empty(); });
                if (over) return;
                bytes = std::exchange(heard, {});
            }
            frames.feed(bytes);
            while (const auto piece = frames.next()) {
                if (piece->empty()) drop();
                else send(*piece);
            }
        }
    }

    void send(std::string_view bytes) {
        if (!link && !open()) return tell(framed({}));
        constexpr std::size_t kMessage = 4096;    // what every message connection carries at once
        for (std::size_t at = 0; at < bytes.size(); at += kMessage) {
            const auto part = bytes.substr(at, kMessage);
            const kal_message out {sizeof(kal_message), const_cast<char*>(part.data()), part.size(), nullptr, 0};
            kal_uintptr sent = 0;
            if (kal_conn_send(*link, &out, &sent) != kal_ok) return;
        }
    }

    bool open() {
        link = reach(directory);
        if (!link) return false;
        const std::uint64_t mine = ++number;
        hearing = std::thread([this, link = *link, mine] {
            std::vector<char> bytes(1u << 16);
            std::array<kal_handle, 64> handles;
            for (;;) {
                kal_message in {sizeof(kal_message), bytes.data(), bytes.size(), handles.data(), handles.size()};
                if (kal_conn_recv(link, &in) != kal_ok || in.len == 0) break;
                for (std::size_t i = 0; i < in.count; ++i) kal_close(handles[i]);    // the machine takes none
                tell(framed({bytes.data(), in.len}));
            }
            if (number == mine) tell(framed({}));    // it ended by itself: whoever offers it is gone
        });
        return true;
    }

    void drop() {
        if (!link) return;
        ++number;
        static_cast<void>(kal::conn::shutdown(*link, kal::conn::shut::both));
        hearing.join();
        kal_close(kal_handle{kal::kind::conn, link->h});
        link.reset();
    }

    fs::path                         directory;
    std::function<void(std::string)> tell;
    std::mutex                       lock;
    std::condition_variable          changed;
    std::string                      heard;
    bool                             over { false };
    std::thread                      passing, hearing;
    std::optional<kal_conn>          link;    // the passing thread's
    std::atomic<std::uint64_t>       number { 0 };
};

Door::Door(fs::path directory, std::function<void(std::string)> tell) : state_(std::make_unique<State>()) {
    state_->directory = std::move(directory);
    state_->tell      = std::move(tell);
    state_->passing   = std::thread([s = state_.get()] { s->pass(); });
}

Door::~Door() {
    {
        const std::scoped_lock held{state_->lock};
        state_->over = true;
    }
    state_->changed.notify_all();
    state_->passing.join();
    state_->drop();
}

void Door::hear(std::string_view bytes) {
    {
        const std::scoped_lock held{state_->lock};
        state_->heard += bytes;
    }
    state_->changed.notify_all();
}

}  // namespace luban::run

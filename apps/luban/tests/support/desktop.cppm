// luban.test.desktop: a person's desktop in memory, and what they see and do there: `luban windows <run> attach` puts windows on it.
export module luban.test.desktop;

import std;
import luban.provision.devices;
import luban.test;
import openhal.link;
import osal.server;
export import osal.headless;

export namespace testing {

class Desktop {
public:
    explicit Desktop(const fs::path& in) {
        fs::create_directories(in);
        const auto at = luban::hear_device("windows", [all = all_](luban::Handle one) -> std::expected<void, std::string> {
            const auto person = std::make_shared<osal::Headless>();
            {
                const std::scoped_lock held{all->lock};
                all->each.push_back(person);
            }
            static_cast<void>(osal::serve(std::make_shared<openhal::link::End>(static_cast<std::uintptr_t>(one.release())), person->stage(), {}));
            const std::scoped_lock held{all->lock};
            std::erase(all->each, person);
            return {};
        }, in.string());
        expect(fatal(at.has_value())) << (at ? "" : at.error());
        named = *at;
    }

    struct Window {
        std::shared_ptr<osal::Headless> at;
        osal::Headless::Window          is;
        std::vector<std::byte>          sees() const {
            const auto seen = at->sees(is.surface);
            return seen ? std::vector<std::byte>(std::as_bytes(std::span{seen->pixels}).begin(), std::as_bytes(std::span{seen->pixels}).end()) : std::vector<std::byte>{};
        }
    };
    // Those that have a picture.
    std::vector<Window> windows() const {
        const std::scoped_lock held{all_->lock};
        std::vector<Window>    out;
        for (const auto& one : all_->each)
            for (const auto& w : one->windows())
                if (w.frames != 0) out.push_back({one, w});
        return out;
    }
    // The one there is, once it is there and no other is.
    Window window() const {
        expect(fatal(eventually([&] { return windows().size() == 1; }, 30s))) << windows().size() << " windows are on the desktop";
        return windows().front();
    }
    bool empty() const { return eventually([&] { return windows().empty(); }, 30s); }

    std::string named;    // what a program finds it by, in OPENSAL

private:
    struct All {
        std::mutex                                   lock;
        std::vector<std::shared_ptr<osal::Headless>> each;
    };
    std::shared_ptr<All> all_ { std::make_shared<All>() };
};

// This command, with its windows on that desktop, until it is told to end.
process shows(const Luban& me, const Desktop& on, std::vector<std::string> words) {
    auto how = me.how(std::move(words));
    how.env.emplace_back("OPENSAL", on.named);
    how.out = stdio::pipe;
    auto one = process::spawn(how);
    expect(fatal(one.has_value()));
    return std::move(*one);
}

}  // namespace testing

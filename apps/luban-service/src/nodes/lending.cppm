// luban.service.nodes.lending: devices of this computer that runs at another of the owner's nodes use now: what is heard, recorded, seen and
// typed here. Each is lent over the visit of whoever asked (luban.service.nodes.visits), by a program that stands where the device is
// (luban.cli.sharing), and is over with that visit. It is kept here, where the person is whose devices they are, and is taken back here.
export module luban.service.nodes.lending;

import std;
import luban.home;
import luban.ipc.client;

export namespace luban {

class Lending {
public:
    struct One {
        std::string              node;       // what the other is called
        std::vector<std::string> devices;
        std::string              by;         // for whom there
        std::int64_t             since { 0 };
        std::function<void()>    ends;
    };
    // While the handle that comes back is there it is one of those that are lent.
    std::shared_ptr<void> add(One one);
    // For the node's person: what is lent now, each with its number; and an end to one.
    Json   told() const;
    Answer end(std::uint32_t number);

private:
    mutable std::mutex           lock_;
    std::map<std::uint32_t, One> all_;
    std::uint32_t                last_ { 0 };
};

// What is asked for, as it is to be: devices this luban lends, of one provider; else why not.
std::expected<std::vector<std::string>, Problems> lent_together(const Json& with);

}  // namespace luban

module :private;

import luban.home.devices;

namespace luban {

std::shared_ptr<void> Lending::add(One one) {
    const std::scoped_lock held{lock_};
    const auto number = ++last_;
    all_.emplace(number, std::move(one));
    return std::shared_ptr<void>(this, [number](void* of) {
        auto& me = *static_cast<Lending*>(of);
        const std::scoped_lock held{me.lock_};
        me.all_.erase(number);
    });
}

Json Lending::told() const {
    const std::scoped_lock held{lock_};
    Json out = Json::array();
    for (const auto& [number, one] : all_) out.push_back({{"number", number}, {"devices", one.devices}, {"node", one.node}, {"for", one.by}, {"since", one.since}});
    return out;
}

Answer Lending::end(std::uint32_t number) {
    std::function<void()> ends;
    {
        const std::scoped_lock held{lock_};
        if (const auto it = all_.find(number); it != all_.end()) ends = it->second.ends;
    }
    if (!ends) return refused(std::format("{}", number), "is the number of nothing that is lent now", "luban node");
    return ends(), nothing();
}

std::expected<std::vector<std::string>, Problems> lent_together(const Json& with) {
    const auto  devices = with.value("devices", std::vector<std::string>{});
    const auto* first   = devices.empty() ? nullptr : device(devices.front());
    for (const auto& name : devices)
        if (const auto* one = device(name); !one || one->lends.empty() || name.contains('@') || one->provider != first->provider) return refused(name.substr(0, 40), "is no device that is lent from here");
    if (devices.empty() || devices.size() > std::size(kDevices)) return refused("a device", "is lent by its name");
    return devices;
}

}  // namespace luban

// luban.agent.network: the network of agents as those of this system have it (luban.agentsys.network): the service of the nodes says
// and hears for them. That service reads what strangers write and is trusted with little: before it is asked to have something said,
// the manager of runs is told what is to come (luban.service.runs.subjects), and nothing else is signed for it.
export module luban.agent.network;

import std;
export import luban.agentsys.network;
import luban.home;
import luban.xbus.node;

export namespace luban {

class Agents_network final : public agentsys::Network {
public:
    Agents_network(Home home, std::shared_ptr<xbus::Node> node) : home_(std::move(home)), node_(std::move(node)) {}

    agentsys::Answer say(std::string_view subject, const agentsys::Json& what) override;
    agentsys::Answer matters(std::string_view subject, std::string_view digest) override;
    agentsys::Answer tasks(std::span<const std::string> about) override;
    agentsys::Answer did(std::string_view subject, const agentsys::Json& work) override;
    agentsys::Answer attest(std::string_view subject, const agentsys::Json& says) override;
    agentsys::Answer record(std::string_view subject) override;
    agentsys::Answer place(std::string_view subject) override;
    agentsys::Answer known(std::string_view subject) override;
    void             changed(std::string_view subject) override;

private:
    agentsys::Answer ask(std::string_view asked, agentsys::Json with, std::string_view subject = {}) const;
    // A `kind`, in the matter `in`, is to be signed for that subject now. `what`: `to` whom, its `body` and `parts`, and whether what
    // it says is `hidden`.
    agentsys::Answer signs(std::string_view subject, std::string_view kind, std::string_view in, agentsys::Json what, const std::function<agentsys::Answer()>& then) const;

    Home                        home_;
    std::shared_ptr<xbus::Node> node_;
};

// What came, as the service of the nodes tells it.
agentsys::Message message_in(const agentsys::Json& told);

}  // namespace luban

module :private;

import luban.ipc.client;
import luban.subos.core;

namespace luban {

namespace {

agentsys::Answer theirs(Answer said) {
    return std::move(said).transform_error([](const Problems& all) {
        return all | std::views::transform([](const subos::Problem& p) { return agentsys::Problem{p.where, p.what, p.help}; }) | std::ranges::to<std::vector>();
    });
}

}  // namespace

agentsys::Message message_in(const agentsys::Json& told) {
    const auto word = [&](const char* name) { return told.value(name, std::string{}); };
    return {.to = word("to"), .from = word("from"), .kind = word("kind"), .matter = word("matter"), .about = word("about"), .begun = told.value("begun", false), .bad = told.value("bad", false)};
}

// The owner is meant where nobody is named.
agentsys::Answer Agents_network::ask(std::string_view asked, agentsys::Json with, std::string_view subject) const {
    if (!subject.empty()) with["subject"] = subject;
    return theirs(ask_service(*node_, home_, "nodes", asked, with));
}

agentsys::Answer Agents_network::signs(std::string_view subject, std::string_view kind, std::string_view in, agentsys::Json what, const std::function<agentsys::Answer()>& then) const {
    if (auto told = ask_service(*node_, home_, "runs", "permit", {{"subject", subject}, {"kind", kind}, {"in", in}, {"what", std::move(what)}}); !told) return theirs(std::move(told));
    return then();
}

agentsys::Answer Agents_network::say(std::string_view subject, const agentsys::Json& what) {
    return signs(subject, what.value("kind", std::string{}), what.value("in", std::string{}), what, [&] { return ask("say", what, subject); });
}
agentsys::Answer Agents_network::matters(std::string_view subject, std::string_view digest) { return ask("matters", {{"matter", digest}}, subject); }
agentsys::Answer Agents_network::tasks(std::span<const std::string> about) {
    return ask("tasks", {{"about", about | std::views::join_with('.') | std::ranges::to<std::string>()}});
}
agentsys::Answer Agents_network::did(std::string_view subject, const agentsys::Json& work) {
    return signs(subject, "work", {}, {{"body", work}, {"hidden", work.value("hidden", false)}}, [&] { return ask("did", work, subject); });
}
agentsys::Answer Agents_network::attest(std::string_view subject, const agentsys::Json& says) {
    return signs(subject, "attest", {}, {{"body", says}}, [&] { return ask("attest", says, subject); });
}
agentsys::Answer Agents_network::record(std::string_view subject) { return ask("record", agentsys::Json::object(), subject); }
agentsys::Answer Agents_network::place(std::string_view subject) { return ask("place", agentsys::Json::object(), subject); }
agentsys::Answer Agents_network::known(std::string_view subject) { return ask("known", agentsys::Json::object(), subject); }

// Where nobody asked for that service yet, there is nobody to tell.
void Agents_network::changed(std::string_view) {
    if (is_there(*node_, "nodes")) static_cast<void>(ask("changed", agentsys::Json::object()));
}

}  // namespace luban

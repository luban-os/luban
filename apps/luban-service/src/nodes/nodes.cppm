// luban.service.nodes: this node, and what those of this system have to do with others: what is agreed on and what was done
// (luban.oanet), and how it gets to somebody by name (luban.oferry). Here alone what strangers write is read; so this program has no
// key, opens no letter, and is told by nobody what to have signed: it asks for that, and the manager of runs says whether it may
// (luban.service.runs.subjects). One node alone needs nothing of the second: what its agents agree on goes from one to the other.
export module luban.service.nodes;

import std;
import luban.home;
import luban.ipc.service;

export namespace luban {

// `settings`: the text of a person's; nothing: it has to do with nobody else. `held`: what keeps it to what is its own, `kernel` or
// `agreed` (luban.service.nodes.apart).
std::expected<void, std::string> serve_the_nodes(const Home& home, Over& over, const std::optional<std::string>& settings, std::string held);
// What it is told when another program is to take its place.
inline constexpr const char* kIsOver = "nodes/over";

}  // namespace luban

module :private;

import luban.ipc.files;
import luban.oanet;
import luban.oferry;
import luban.service.nodes.settings;
import luban.service.nodes.visits;
import luban.sha.sha256;
import luban.xbus.node;
import mcpplibs.os.fs;
import mcpplibs.os.random;
import openself;

namespace luban {

namespace {

namespace os = mcpplibs::os;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;
using oself::Statement;

constexpr auto        kTick    = 500ms;
constexpr auto        kIdle    = 5s;       // without a question, where it has to do with nobody else
constexpr auto        kGoing   = 3s;
constexpr auto        kKnown   = 30s;      // how long what the manager said of this system is taken for so
constexpr auto        kAnew    = 1s;       // and for how long at least, however often somebody is asked for who is not in it
constexpr auto        kResolves = 5s;      // for a name of the DNS
constexpr std::size_t kNames   = 100;      // of these that are known for a while
constexpr std::size_t kGiven   = 100;      // cards that nobody here asked for
constexpr auto        kSees    = 1min;     // between looks at what waits, and what is over
constexpr auto        kKept    = 1h;       // between looks at whom there is something to do with
constexpr std::int64_t kGoesFor = std::chrono::milliseconds{std::chrono::days{14}}.count();    // a statement that lasts is tried for so long
constexpr std::size_t kInboxes = 2, kLooksAt = 200;        // nodes that take letters for those here, of so many that are known
constexpr int         kMisses  = 3;
constexpr const char* const kOwn = "parts";
constexpr const char* const kTheirs = "theirs";    // files that go with what somebody here said, and with what others did
constexpr const char* const kUnjoined = "unjoined";    // owners' words that this node is theirs, each until its person says so too
constexpr std::size_t       kOwners   = 100;           // of them
constexpr const char* const kDraws  = "draws";     // of each matter in which one is drawn, the number that names who, until it is told
constexpr std::string_view  kBeside = "beside";    // whoever brought what lay beside a work, as one neighbour among the others
constexpr std::size_t kPlace = 4 << 20;            // the most of a file that lies there
constexpr std::uint64_t kPart  = 64 << 20;                 // the most of a file that goes with a statement; and of all that are kept
constexpr std::uint64_t kRoom  = std::uint64_t{2} << 30;
constexpr auto        kKeeps   = std::chrono::days{90};    // as long as a statement may be good for
constexpr std::string_view kAsks[] = {"node", "card", "node-meet", "say", "matters", "matter-keep", "matter-part", "tasks", "did", "attest", "record", "place", "place-read", "path", "pair", "known", "changed", "hello"};
// What the one beside it answers where it has to do with others (luban.service.nodes.visits).
constexpr std::string_view kReach = "node-reach";

std::unexpected<Problems> no(std::string where, std::string what, std::string help = {}) { return std::unexpected(Problems{{std::move(where), std::move(what), std::move(help)}}); }
std::string word(const Json& with, const char* name) { return with.value(name, std::string{}); }
Json        plain_json(const oself::Json& one) { return Json::parse(one.dump(-1, ' ', false, oself::Json::error_handler_t::replace)); }
oself::Json ordered(const Json& one) { return oself::Json::parse(one.dump(-1, ' ', false, Json::error_handler_t::replace)); }
std::string class_of(const oself::Json& body) {
    std::string out;
    if (const auto it = body.find("class"); it != body.end() && it->is_array())
        for (const auto& one : *it)
            if (one.is_string()) out += (out.empty() ? "" : ".") + one.get<std::string>();
    return out;
}
std::vector<std::string> words_of(std::string_view about) {
    std::vector<std::string> out;
    for (const auto part : about | std::views::split('.')) out.emplace_back(std::string_view{part});
    return out;
}

class Nodes final : public oanet::System, public oferry::System {
public:
    Nodes(const Home& home, std::shared_ptr<xbus::Node> node, Node_settings settings, std::string held);
    ~Nodes() override;

    void run(Over& over);

    // ── this system, for what is agreed on and for how it gets there ──
    std::int64_t                 now() override { return luban::now(); }
    std::optional<Statement>     sign(std::string_view subject, Statement what) override;
    bool                         is_here(std::string_view subject) override;
    std::optional<oself::Known>  known(std::string_view subject) override;
    void                         post(const Statement& what, std::span<const oanet::Name> to) override;
    void                         came(std::string_view subject, const Statement& what) override;
    std::string                  node() override { return who().node; }
    std::vector<std::string>     subjects() override { return who().subjects | std::views::keys | std::ranges::to<std::vector>(); }
    std::string                  card(std::string_view subject) override;
    oferry::Domain               domain() override;
    std::vector<std::string>     expects() override;
    void                         seeks() override;
    void                         found(std::string_view node) override;
    std::vector<std::string>     inbox() override;
    bool                         takes(std::string_view subject) override { return in_reach(settings_.takes, subject); }
    bool                         relays(std::string_view from, std::string_view to) override { return in_reach(settings_.relays, from) && in_reach(settings_.relays, to); }
    oferry::Given                given(const oferry::Letter& letter, std::string_view from) override;
    void                         went(const oferry::Letter& letter, std::string_view node) override;
    void                         stays(const oferry::Letter& letter, std::string_view card) override;
    std::optional<oferry::Content> content(std::string_view peer, std::string_view digest) override;
    std::function<void(oferry::Way)> bus(std::string_view peer) override;

private:
    // Who is of this system, as the manager of runs said it last.
    struct Who {
        std::string                                             node, owner;
        std::map<std::string, std::string, std::less<>>         subjects;    // what each is called here
        std::string                                             kept;        // where the keys are
        std::uint64_t                                           n { 0 };
        std::vector<std::string>                                nodes;       // of the same owner
        std::string                                             admin, primary;    // two of them, or empty
        std::optional<oself::Bytes32>                           secret;
        std::string                                             said;        // the owner's statement of them
    };
    // A statement on its way to one of another system; it goes with the newest card of whoever says it. Without one the card is all there
    // is to tell.
    struct Out {
        std::string  to, from, text, letter;    // of the letter it is in; empty: it is in none yet
        std::int64_t until { 0 };
    };

    Answer                   ask(std::string_view what, const Json& with) const;    // of the manager of runs
    Who                      who();
    void                     forget_who();
    static bool              joins(const Who& is);
    std::vector<std::string> addresses(std::string_view host);
    bool                     in_reach(openferry::TakesFor whom, std::string_view subject);
    oferry::Contacts&        contacts() { return ferry_ ? ferry_->contacts() : *contacts_; }
    // Whether somebody is of another owner: what they wrote may be written to lead whoever reads it, and is told as that.
    bool                     is_outside(std::string_view subject) { return !in_reach(openferry::TakesFor::domain, subject); }
    // What one of this system is called here; empty: it is of another.
    std::string              here(std::string_view subject) {
        const auto is = who();
        const auto it = is.subjects.find(subject);
        return subject == is.owner ? "the owner" : it == is.subjects.end() ? std::string{} : it->second.empty() ? "this node" : std::format("agent {}", it->second);
    }
    std::string              subject_in(const Json& with, const char* name = "subject") { const auto is = word(with, name); return is.empty() ? who().owner : is; }

    void                     attend(xbus::Call call, std::string_view asked);
    Answer                   answer(std::string_view asked, const Json& with, const Handles& brought, Handles& out);
    Answer                   shown();
    Answer                   say(const Json& with);
    Answer                   matters(const std::string& subject, std::string_view digest);
    Answer                   record(const std::string& subject);
    Answer                   place(const std::string& subject);
    Answer                   read_place(const Json& with, const Handles& brought);
    Json                     drawn(std::span<const Statement> said) const;
    Answer                   meet(const std::string& cards);
    Answer                   pair(const Json& with);
    void                     pairs_no_more();
    Answer                   keep(const Handles& brought);
    Answer                   part(const Json& with, Handles& out);
    std::expected<std::string, std::string> write_down(const char* where, const std::function<std::expected<void, std::string>(const std::function<bool(std::string_view)>&)>& from);
    void                     forget_files();
    std::expected<std::string, Problems> whole(std::string_view digest, const std::string& subject) const;    // of a matter, by how its digest begins

    void                     works_off();
    void                     later(std::function<void()> what);
    void                     keep_out(Out one);
    void                     send_out();
    bool                     seal_and_send(Out& one, const std::string& theirs);    // by the card of whom it is to
    void                     write_out() const;
    void                     tell_domain();
    void                     look();
    void                     choose_inboxes();
    void                     met_some();
    bool                     is_of_domain(const std::string& cards, const std::string& text);
    void                     keep_unjoined(const std::string& cards, const Statement& said);
    void                     keep_those_met();

    Home                               home_;
    std::shared_ptr<xbus::Node>        node_;
    Node_settings                      settings_;
    std::string                        held_, root_;    // what holds this program; of the bus
    mutable std::mutex                 lock_;         // of what follows
    std::optional<std::pair<Who, Clock::time_point>>                              who_;
    std::map<std::string, std::pair<std::string, Clock::time_point>, std::less<>> cards_, names_;    // by a subject; by a host, its address
    std::vector<Out>                   out_;
    std::optional<Clock::time_point>   kept_;         // when those there is something to do with were looked for
    bool                               looked_ { false };
    std::vector<std::string>           chosen_;       // of the nodes that are known, those that take letters for those here
    std::map<std::string, int, std::less<>> missed_;    // at how many looks in a row one of them did not
    std::uint64_t                      told_ { 0 };   // up to which of the owner's statements the other nodes were sent
    std::mutex                         work_;         // of what is done one after another, beside whoever asked
    std::condition_variable            works_;
    std::deque<std::function<void()>>  todo_;
    bool                               over_ { false };
    std::atomic<int>                   attending_ { 0 };
    std::atomic<Clock::rep>            asked_ { Clock::now().time_since_epoch().count() };
    std::unique_ptr<oferry::Contacts>  contacts_;     // where there is no ferry
    std::unique_ptr<oferry::Ferry>     ferry_;
    std::unique_ptr<oferry::Door>      door_;
    std::string                        no_door_;      // why there is none that was asked for
    std::shared_ptr<oferry::Link>      link_;         // under the lock: the ferry's threads ask for it as well
    std::shared_ptr<oferry::Pairing>   pairing_;      // under the lock
    oanet::Keeper                      keeper_;
    std::jthread                       worker_;
};

Nodes::Nodes(const Home& home, std::shared_ptr<xbus::Node> node, Node_settings settings, std::string held)
    : home_(home), node_(std::move(node)), settings_(std::move(settings)), held_(std::move(held)), root_(xbus::host_root()), keeper_(home.node() / "matters", *this) {
    const auto text = read_file(home_.node() / "out.json").value_or(std::nullopt);
    for (const auto& one : text ? read_json(*text) : Json::array())
        if (one.is_object()) out_.push_back({word(one, "to"), word(one, "from"), word(one, "text"), word(one, "letter"), one.value("until", std::int64_t{0})});
    if (const auto told = read_file(home_.node() / "told").value_or(std::nullopt)) std::from_chars(told->data(), told->data() + told->size(), told_);
    worker_ = std::jthread{[this] { works_off(); }};
    if (!settings_.on) {
        contacts_ = std::make_unique<oferry::Contacts>(home_.node() / "ferry" / "contacts", settings_.knows, kGiven);
        return;
    }
    std::vector<std::unique_ptr<oferry::Maker>> makers;
    makers.push_back(oferry::tcp([this](std::string_view host) { return addresses(host); }));
    ferry_ = std::make_unique<oferry::Ferry>(home_.node() / "ferry", static_cast<oferry::System&>(*this), std::move(makers), oferry::Bounds{.contacts = settings_.knows, .given = kGiven, .silent = settings_.forgets});
    if (!settings_.listen.empty()) {
        auto door = oferry::Door::open(settings_.listen, [this](oferry::Way way) { ferry_->came(std::move(way)); });
        if (door) door_ = std::move(*door);
        else no_door_ = door.error();
    }
    // By datagrams two nodes come to reach one another directly where no connection can be made to either, as behind the routers of two homes
    // (openferry 5.8): at the port others come in at, where there is one. Where no such socket is to be had what goes through another stays there.
    auto by = oferry::Endpoint::parse(settings_.listen).value_or(oferry::Endpoint{});
    by.port = door_ ? door_->port() : std::uint16_t{0};
    if (auto sockets = oferry::udp(by)) ferry_->datagrams(std::move(*sockets), door_ != nullptr);
    if (!settings_.link) return;
    auto link = std::make_shared<oferry::Link>(door_ ? door_->port() : std::uint16_t{0}, [this] {
        const auto is = who();
        return oferry::Link::Finds{.secret = is.secret, .joins = joins(is), .lacks = is.secret && ferry_->lacks()};
    }, [this](std::string at, bool pairs) { pairs ? ferry_->meets(std::move(at)) : ferry_->heard(std::move(at)); });
    const std::scoped_lock one{lock_};
    link_ = std::move(link);
}

Nodes::~Nodes() {
    static_cast<void>([&] { const std::scoped_lock held{lock_}; return std::exchange(link_, nullptr); }());    // ends outside of the lock
    door_.reset();
    {
        const std::scoped_lock held{work_};
        over_ = true;
    }
    works_.notify_all();
    if (worker_.joinable()) worker_.join();
    ferry_.reset();
}

// ── what is done beside whoever asked ────────────────────────────────

void Nodes::later(std::function<void()> what) {
    {
        const std::scoped_lock held{work_};
        if (over_) return;
        todo_.push_back(std::move(what));
    }
    works_.notify_all();
}

void Nodes::works_off() {
    for (;;) {
        std::function<void()> next;
        {
            std::unique_lock held{work_};
            works_.wait(held, [&] { return over_ || !todo_.empty(); });
            if (todo_.empty()) return;
            next = std::move(todo_.front());
            todo_.pop_front();
        }
        next();
    }
}

// ── the manager of runs ──────────────────────────────────────────────

Answer Nodes::ask(std::string_view what, const Json& with) const { return ask_service(*node_, home_, "runs", what, with); }

Nodes::Who Nodes::who() {
    {
        const std::scoped_lock held{lock_};
        if (who_ && Clock::now() < who_->second) return who_->first;
    }
    const auto said = ask("node-who", Json::object());
    const std::scoped_lock held{lock_};
    if (!said) return who_ ? who_->first : Who{};    // as it was, where it cannot be told
    Who out {.node = word(*said, "node"), .owner = word(*said, "owner"), .subjects = {}, .kept = word(*said, "kept"), .n = 0, .nodes = {}, .admin = {}, .primary = {}, .secret = {}, .said = {}};
    for (const auto& one : said->value("subjects", Json::array())) out.subjects.emplace(word(one, "name"), word(one, "called"));
    if (const auto d = said->find("domain"); d != said->end())
        out.n = d->value("n", std::uint64_t{0}), out.nodes = d->value("nodes", std::vector<std::string>{}), out.secret = oself::bytes32(word(*d, "secret")), out.said = word(*d, "text"), out.admin = word(*d, "admin"), out.primary = word(*d, "primary");
    // One that is new is told of where letters are kept for those here.
    const bool grew = who_ && std::ranges::any_of(out.subjects | std::views::keys, [&](const std::string& one) { return !who_->first.subjects.contains(one); });
    who_ = {out, Clock::now() + kKnown};
    if (grew && ferry_) later([this] { ferry_->changed(); });
    return out;
}

// One that was made a moment ago is here, whatever was known before; that is asked for once in a while, however many names strangers say.
bool Nodes::is_here(std::string_view subject) {
    if (who().subjects.contains(subject)) return true;
    {
        const std::scoped_lock held{lock_};
        if (who_ && Clock::now() < who_->second - kKnown + kAnew) return false;
        if (who_) who_->second = {};
    }
    return who().subjects.contains(subject);
}

void Nodes::forget_who() {
    const std::scoped_lock held{lock_};
    if (who_) who_->second = {};    // it is what the next is held against, and what holds where nobody can say it
    cards_.clear();
}

std::optional<Statement> Nodes::sign(std::string_view subject, Statement what) {
    return oself::signed_by(std::move(what), {.key = {}, .sign = [&](std::string_view text) {
        return ask("node-sign", {{"subject", subject}, {"text", text}}).transform([](const Json& said) { return word(said, "signature"); }).value_or("");
    }});
}

std::string Nodes::card(std::string_view subject) {
    if (!is_here(subject)) return {};
    {
        const std::scoped_lock held{lock_};
        if (const auto it = cards_.find(subject); it != cards_.end() && Clock::now() < it->second.second) return it->second.first;
    }
    Json at = Json::array();
    for (const auto& one : settings_.at) at.push_back({{"by", "tcp"}, {"to", one}});
    const auto said = ask("node-card", {{"subject", subject}, {"at", at}, {"inbox", inbox()}});
    if (!said) return {};
    const std::scoped_lock held{lock_};
    return cards_.insert_or_assign(std::string{subject}, std::pair{word(*said, "card"), Clock::now() + kKnown}).first->second.first;
}

oferry::Domain Nodes::domain() {
    auto is = who();
    return {.nodes = std::move(is.nodes), .secret = is.secret};
}

// Of an owner who is elsewhere, and whose word of their nodes did not come yet.
bool Nodes::joins(const Who& is) { return !is.owner.empty() && !is.secret && !is.subjects.contains(is.owner); }

std::vector<std::string> Nodes::expects() {
    const auto is = who();
    if (!joins(is)) return {};
    auto all = contacts().nodes(kLooksAt);
    std::erase_if(all, [&](const std::string& name) { const auto one = contacts().find(name); return !one || one->card().answers != is.owner; });
    return all;
}

void Nodes::seeks() {
    const auto link = [&] { const std::scoped_lock held{lock_}; return link_; }();
    if (link) static_cast<void>(link->say(true));
}

// It may take letters for those here, and there may be something for it.
void Nodes::found(std::string_view) {
    later([this] {
        choose_inboxes();
        ferry_->changed();
        send_out();
    });
}

// ── two nodes become one owner's (openferry 10.5) ────────────────────

// What is here finds the other and carries what the two persons say. Whom it takes in, and whose this node is, the command of the person
// has done by the manager of runs, once both agreed.
Answer Nodes::pair(const Json& with) {
    using openferry::Stays;
    const auto op = word(with, "op");
    if (!ferry_) return no("this node", "has to do with no others", "luban node set");
    auto pairing = [&] { const std::scoped_lock held{lock_}; return pairing_; }();
    if (op == "end") return pairs_no_more(), nothing();
    if (op == "begin") {
        forget_who();
        const auto is = who();
        if (is.node.empty()) return no("this node", "cannot be told: the manager of runs does not say it");
        std::vector<std::string>    at;
        std::optional<oferry::Line> made, read;
        if (const auto text = word(with, "with"); text.starts_with(openferry::line_word)) {
            auto line = oferry::read_line(text, now());
            if (!line) return no("the line", line.error() == openferry::Fault::ended ? "is over: it is good for five minutes" : "does not read", "a new one: luban node pair, at the other computer");
            at = line->at, read = std::move(*line);
        } else if (!text.empty()) {
            if (!oferry::place_in(text)) return no(std::format("`{}`", text), "is no address and port, and no line that `luban node pair` gave", "192.168.1.10:7411");
            at.push_back(text);
        } else if (door_ && !settings_.at.empty()) made = oferry::new_line(is.node, settings_.at, now());
        const bool owns = is.subjects.contains(is.owner);
        pairing = std::make_shared<oferry::Pairing>(oferry::Pairing::Is{.node = is.node, .called = settings_.called, .adds = owns, .joins = is.nodes.size() <= 1}, made, read);
        const auto link = [&] {
            const std::scoped_lock held{lock_};
            pairing_ = pairing;
            return link_;
        }();
        ferry_->pairs(pairing);
        if (link && !read) link->pairs(true);
        for (auto& one : at) ferry_->meets(std::move(one), true);
        return Json{{"line", made ? oferry::text_of(*made) : std::string{}}, {"comes_in", door_ != nullptr}};
    }
    if (!pairing) return no("this node", "does not pair now", "luban node pair");
    const auto node = word(with, "node");
    if (op == "refuse") return pairing->refuses(node), nothing();
    if (op == "added") return pairing->added(node), nothing();
    if (op == "agree") {
        // To what the person was shown, and to nothing that was said since.
        const auto stays = word(with, "stays") == "here" ? Stays::one : Stays::other;
        const auto is    = who();
        const auto cards = (stays == Stays::one ? card(is.owner) : std::string{}) + card(is.node);
        if (!pairing->agrees(node, stays, cards)) return no("that node", "is not there any more, or its time was over", "luban node pair, at both");
        return nothing();
    }
    if (op != "state") return refused("pair", "has no such part");
    Json out {{"over", pairing->over()}, {"others", Json::array()}};
    for (const auto& one : pairing->others())
        out["others"].push_back({{"node", one.node}, {"called", one.called}, {"digits", one.digits}, {"lined", one.lined}, {"stays", one.stays == Stays::one ? "here" : one.stays == Stays::other ? "there" : "neither"},
                                 {"here", one.here}, {"there", one.there}, {"cards", one.cards}, {"told", one.told}});
    // Whoever goes away in the middle ends nothing by that: nobody asks any more, and its time ends it.
    if (pairing->over()) pairs_no_more();
    return out;
}

void Nodes::pairs_no_more() {
    const auto link = [&] {
        const std::scoped_lock held{lock_};
        pairing_ = nullptr;
        return link_;
    }();
    ferry_->pairs(nullptr);
    if (link) link->pairs(false);
}

// The addresses of a name of the DNS, as the system says it to the program outside: this one finds nothing of the system's.
std::vector<std::string> Nodes::addresses(std::string_view host) {
    const std::string name {host};
    {
        const std::scoped_lock held{lock_};
        if (const auto it = names_.find(name); it != names_.end() && Clock::now() < it->second.second) return {it->second.first};
    }
    const auto said = node_->call("nodes/node-address", Json{{"host", name}}.dump(), kResolves);
    const auto is   = said ? answer_of(*said | std::views::join | std::ranges::to<std::string>()) : refused("a name", said.error().message);
    if (!is) return {};
    const std::scoped_lock held{lock_};
    if (names_.size() >= kNames) names_.clear();
    return {names_.insert_or_assign(name, std::pair{word(*is, "address"), Clock::now() + kKnown}).first->second.first};
}

std::optional<oself::Known> Nodes::known(std::string_view subject) {
    if (const auto own = card(subject); !own.empty())
        if (auto is = oself::read_card(own, now())) return oself::Known{std::move(*is)};
    return contacts().find(subject);
}

// Whether somebody is one of those a setting names: a node of the same owner, or who answers to them; one that somebody here has
// to do with; one that is known at all.
bool Nodes::in_reach(openferry::TakesFor whom, std::string_view subject) {
    using enum openferry::TakesFor;
    if (whom == none) return false;
    const auto is = who();
    if (std::ranges::contains(is.nodes, subject) || subject == is.owner || is.subjects.contains(subject)) return true;
    const auto one = contacts().find(subject);
    if (one && !is.owner.empty() && one->card().answers == is.owner && one->check(one->card().statement.text(), one->card().statement.when)) return true;
    if (whom == openferry::TakesFor::domain) return false;
    if (whom == openferry::TakesFor::known && one) return true;
    const auto said = ask_service(*node_, home_, "agents", "related", {{"whom", subject}});
    return said && said->value("related", false);
}

std::vector<std::string> Nodes::inbox() {
    if (!settings_.inbox.empty()) return settings_.inbox;
    const std::scoped_lock held{lock_};
    return chosen_;
}

// Where not everybody can come to this node, and its person named nobody that takes letters for those here, two do of those it knows:
// one that everybody can come to first, the owner's own before another's, and then the one something passed with last. One that turns
// out not to makes room for another.
void Nodes::choose_inboxes() {
    if (!ferry_ || !settings_.inbox.empty() || std::ranges::any_of(settings_.at, oferry::is_for_all)) return;
    const auto is    = who();
    const auto waits = ferry_->stands().inboxes;
    // One of its own that is on this link needs no address in its card.
    auto own = is.nodes;
    own.append_range(expects());
    std::vector<std::string>                 able;
    std::set<std::string, std::less<>>       to_all;
    for (const auto& name : ferry_->nearby())
        if (name != is.node && std::ranges::contains(own, name)) able.push_back(name);
    for (const auto& name : contacts().nodes(kLooksAt))
        if (const auto one = contacts().find(name); one && name != is.node)
            if (const auto reach = oferry::read_reach(one->card().statement.body, now()); reach && !reach->at.empty()) {
                if (!std::ranges::contains(able, name)) able.push_back(name);
                if (std::ranges::any_of(reach->at, oferry::is_for_all, &oferry::At::to)) to_all.insert(name);
            }
    {
        const std::scoped_lock held{lock_};
        for (const auto& one : chosen_) missed_[one] = std::ranges::contains(waits, one) ? 0 : missed_[one] + 1;
        std::ranges::stable_sort(able, {}, [&](const std::string& one) {
            const auto missed = missed_.find(one);
            return std::tuple{missed != missed_.end() && missed->second >= kMisses, !to_all.contains(one), !std::ranges::contains(own, one), !std::ranges::contains(chosen_, one)};
        });
        if (able.size() > kInboxes) able.resize(kInboxes);
        std::ranges::sort(able);
        if (able == chosen_) return;
        chosen_ = able;
        cards_.clear();    // they say where letters go
    }
    ferry_->changed();
    // Whoever has something to do with one of those here is told where that one is found now.
    std::set<std::pair<std::string, std::string>> whom;
    for (const auto& [subject, called] : is.subjects)
        for (const auto& line : keeper_.matters(subject))
            if (!openanet::over(line.matter.state) && !line.with.empty() && !is.subjects.contains(line.with)) whom.emplace(subject, line.with);
    const std::scoped_lock held{lock_};
    for (const auto& [subject, with] : whom)
        if (std::ranges::none_of(out_, [&](const Out& one) { return one.from == subject && one.to == with && one.letter.empty(); })) out_.push_back({with, subject, {}, {}, now() + kGoesFor});
    if (!whom.empty()) write_out();
}

// ── what comes, and what goes ────────────────────────────────────────

// Something new for one of this system. Said beside whoever brought it, who holds what is agreed on.
void Nodes::came(std::string_view subject, const Statement& s) {
    const bool begins  = s.kind == openanet::kind::propose, in = !s.in.empty();
    const auto propose = begins ? std::optional{s} : [&]() -> std::optional<Statement> {
        auto said = in ? keeper_.said_in(s.in) : std::vector<Statement>{};
        return said.empty() ? std::nullopt : std::optional{std::move(said.front())};
    }();
    Json told {{"to", subject == who().owner ? std::string{} : std::string{subject}}, {"from", s.from}, {"kind", s.kind}, {"matter", in ? s.in : s.digest}, {"about", propose ? class_of(propose->body) : ""},
               {"begun", !begins && propose.has_value()}, {"bad", s.kind == openanet::kind::close && oself::text_in(s.body, "outcome") == "disputed"}};
    later([this, told = std::move(told)] { static_cast<void>(ask_service(*node_, home_, "agents", "came", told)); });
}

void Nodes::post(const Statement& what, std::span<const oanet::Name> to) {
    for (const auto& one : to) {
        // Without others there is nobody it could go to now; it is said as it stands, and goes when there are.
        const auto until = std::min(what.until.value_or(std::numeric_limits<std::int64_t>::max()), what.when + kGoesFor);
        keep_out({one, what.from, what.text(), {}, until});
    }
    later([this] { send_out(); });
}

void Nodes::keep_out(Out one) {
    const std::scoped_lock held{lock_};
    out_.push_back(std::move(one));
    write_out();
}

// Under the lock.
void Nodes::write_out() const {
    Json all = Json::array();
    for (const auto& one : out_) all.push_back({{"to", one.to}, {"from", one.from}, {"text", one.text}, {"letter", one.letter}, {"until", one.until}});
    std::error_code ignored;
    std::filesystem::create_directories(home_.node(), ignored);
    static_cast<void>(write_file(home_.node() / "out.json", all.dump(-1, ' ', false, Json::error_handler_t::replace)));
}

// A letter for each that is in none yet, by the newest card there is of whom it is to.
void Nodes::send_out() {
    if (!ferry_) return;
    std::vector<Out> these;
    {
        const std::scoped_lock held{lock_};
        const auto             at = now();
        if (std::erase_if(out_, [&](const Out& one) { return one.until < at; }) != 0) write_out();
        for (const auto& one : out_)
            if (one.letter.empty()) these.push_back(one);
    }
    for (auto& one : these) {
        const auto known = ferry_->ask(one.to);
        if (!known) continue;
        // Whoever was met on the way may take letters for those here, and that is said in the card that goes with this one.
        if (inbox().empty()) choose_inboxes();
        if (!seal_and_send(one, known->card().statement.text())) continue;
        const std::scoped_lock held{lock_};
        for (auto& it : out_)
            if (it.letter.empty() && it.to == one.to && it.from == one.from && it.text == one.text) it.letter = one.letter;
        write_out();
    }
}

bool Nodes::seal_and_send(Out& one, const std::string& theirs) {
    const auto is    = oself::read_card(theirs, now());
    const auto reach = is ? oferry::read_reach(is->statement.body, now()) : oferry::Result<oferry::Reach>{std::unexpected(openferry::Fault::closed)};
    // With whose it is goes where that one is found, whoever passes it on; and with the owner's word of their nodes, where these are.
    auto cards = ferry_->cards_of(one.from);
    if (!reach || reach->key.empty() || cards.empty()) return false;
    if (const auto us = who(); one.from == us.owner && one.text == us.said)
        for (const auto& node : us.nodes)
            if (const auto known = contacts().find(node); known && node != one.to) cards += known->card().statement.text();
    const auto letter = oferry::seal(cards + one.text, one.to, reach->key, std::min(one.until, now() + static_cast<std::int64_t>(openferry::kept.count())));
    if (!letter || !ferry_->send(*letter)) return false;
    one.letter = letter->digest();
    return true;
}

void Nodes::went(const oferry::Letter& letter, std::string_view) {
    const auto             digest = letter.digest();
    const std::scoped_lock held{lock_};
    if (std::erase_if(out_, [&](const Out& one) { return one.letter == digest; }) != 0) write_out();
}

void Nodes::stays(const oferry::Letter& letter, std::string_view card) {
    const auto             digest = letter.digest();
    const std::scoped_lock held{lock_};
    for (auto& one : out_)
        if (one.letter == digest) one.letter.clear();    // its time was over, or the key is another: it is sealed again while it is to go
    write_out();
    if (!card.empty()) later([this] { send_out(); });
}

oferry::Given Nodes::given(const oferry::Letter& letter, std::string_view from) {
    const auto said = ask("node-open", {{"to", letter.to}, {"key", letter.key}, {"bytes", hex_of(letter.bytes)}});
    if (!said) {
        // It is not for a key that is here: whoever wrote it is told the newest. Where nobody could say so, it comes again.
        const bool gone = !said.error().empty() && said.error().front().what.contains("no more");
        return {.took = false, .card = gone ? card(letter.to) : std::string{}};
    }
    const auto  text = bytes_in(word(*said, "text")).value_or("");
    std::string cards;
    for (const auto& s : oself::read_all(text).value_or(std::vector<Statement>{})) {
        if (s.kind == openself::kind::card) {
            cards += s.text();
            static_cast<void>(contacts().take(s.text(), now(), from));    // nobody here asked for it, until something goes to them
        } else if (s.kind == openferry::kind::domain) {
            if (!is_of_domain(cards, s.text())) keep_unjoined(cards, s);
        } else {
            contacts().passed(s.from, false);
            static_cast<void>(keeper_.take(s.text(), from));    // one that is not good is told to nobody
        }
    }
    return {.took = true, .card = {}};
}

std::optional<oferry::Content> Nodes::content(std::string_view, std::string_view digest) {
    // Whoever can name it was told of it: its name is what is in it. What is from others is theirs to give.
    if (!openself::is_digest(digest)) return std::nullopt;
    const auto      file = home_.node() / kOwn / digest;
    std::error_code none;
    const auto      size = std::filesystem::file_size(file, none);
    if (none) return std::nullopt;
    auto in = std::make_shared<std::ifstream>(file, std::ios::binary);
    return oferry::Content{.size = size, .next = [in] {
        std::string piece(1 << 18, '\0');
        in->read(piece.data(), static_cast<std::streamsize>(piece.size()));
        piece.resize(static_cast<std::size_t>(in->gcount()));
        return piece;
    }};
}

// The owner's word of which nodes are theirs, with their card. Whether it was the owner's.
bool Nodes::is_of_domain(const std::string& cards, const std::string& text) {
    const auto done = ask("node-domain", {{"cards", cards}, {"text", text}});
    if (done && done->value("anew", false)) {
        forget_who();
        // Where the owner's other nodes are came with it. They are this node's own from now on, and not cards that nobody asked for.
        for (const auto& c : oself::read_all(cards).value_or(std::vector<Statement>{})) static_cast<void>(contacts().take(c.text(), now(), kBeside));
        for (const auto& node : who().nodes) contacts().passed(node), contacts().keep(node, true);
        if (ferry_)
            later([this] {
                choose_inboxes();
                ferry_->changed();
            });
    }
    return done.has_value();
}

// Somebody else's word that this node is theirs is kept until its person says so too: `add` there may come before `join` here. The
// last one of each who said so, and of many the latest.
void Nodes::keep_unjoined(const std::string& cards, const Statement& said) {
    const auto nodes = said.body.find("nodes");
    if (nodes == said.body.end() || !nodes->is_array() || !std::ranges::contains(*nodes, oself::Json(who().node))) return;
    for (const auto& c : oself::read_all(cards).value_or(std::vector<Statement>{})) {
        const auto by = oself::read_card(c, now());
        if (!by || by->name() != said.from || !oself::check(said.text(), &by->keys, now())) continue;
        const auto      in = home_.node() / kUnjoined;
        std::error_code none;
        std::filesystem::create_directories(in, none);
        static_cast<void>(write_file(in / said.from, c.text() + said.text()));
        std::vector<std::pair<std::filesystem::file_time_type, std::filesystem::path>> all;
        for (const auto& one : std::filesystem::directory_iterator{in, none}) all.emplace_back(one.last_write_time(none), one.path());
        std::ranges::sort(all);
        for (const auto& [when, file] : all | std::views::take(all.size() > kOwners ? all.size() - kOwners : 0)) std::filesystem::remove(file, none);
        return;
    }
}

// What comes by it is not read here: it is passed on to the program beside this one, where whoever opened it proves the name again.
std::function<void(oferry::Way)> Nodes::bus(std::string_view peer) {
    // Whom it comes for is said to the program that is trusted, beyond this one: here it is seen whether anybody from there is heard. The
    // owner at another of their nodes is, also where that node may do nothing by itself: a device of this one is asked for there.
    const auto is = who();
    if (peer == is.node || !std::ranges::contains(is.nodes, peer) || (settings_.own && !settings_.lets)) return {};
    return [this](oferry::Way way) { static_cast<void>(pass_on(home_, kCame, *way)); };
}

// The owner's nodes are told by the owner who they are; each is a letter to that node.
void Nodes::tell_domain() {
    const auto is = who();
    if (!ferry_ || is.said.empty() || is.n <= told_ || !is.subjects.contains(is.owner)) return;
    if (card(is.owner).empty()) return;
    for (const auto& node : is.nodes)
        if (node != is.node) keep_out({node, is.owner, is.said, {}, now() + kGoesFor});
    told_ = is.n;
    static_cast<void>(write_passing(home_.node() / "told", std::to_string(told_)));
    send_out();
}

// Those with whom something is agreed on that is not over are known until it is (openferry 8.2).
void Nodes::keep_those_met() {
    const auto is = who();
    if (is.node.empty()) return;
    std::set<std::string, std::less<>> names {std::from_range, is.nodes};
    for (const auto& line : keeper_.matters()) {
        using enum openanet::State;
        const auto state = line.matter.state;
        if (openanet::over(state) || state == unknown) continue;    // or its time is
        // Not whoever only asked for something, nor all who say that they are at an open task: anybody can.
        const bool gives = is.subjects.contains(line.propose.from);
        if (gives ? !oanet::is_open(line.propose) || state == delivered || state == disputed : state != proposed) names.insert(gives ? line.with : line.propose.from);
    }
    contacts().keep_only(names);
}

void Nodes::look() {
    keeper_.forget_old();
    forget_files();
    // Where it was not here before, whoever of its own is there is to say so.
    const auto link = [&] { const std::scoped_lock held{lock_}; return link_; }();
    if (link) static_cast<void>(link->say(!std::exchange(looked_, true)));
    const bool keeps = !kept_ || Clock::now() - *kept_ >= kKept;
    if (keeps) kept_ = Clock::now();
    later([this, keeps] {
        forget_who();
        if (keeps) keep_those_met();
        choose_inboxes();
        tell_domain();
        send_out();
    });
}

// ── the questions ────────────────────────────────────────────────────

Answer Nodes::shown() {
    const auto is = who();
    if (is.node.empty()) return no("this node", "cannot be told: the manager of runs does not say it");
    Json out {{"settings", settings_.print}, {"domain", is.n}, {"lets", settings_.lets ? "domain" : "none"}, {"node", is.node}, {"owner", is.owner}, {"owns", is.subjects.contains(is.owner)}, {"called", settings_.called}, {"keys", is.kept}, {"held", held_}, {"nodes", is.nodes}, {"on", settings_.on}, {"admin", is.admin}, {"primary", is.primary}, {"own", settings_.own}, {"tries", settings_.tries},
              {"contacts", contacts().size()}, {"takes", openferry::name_of(settings_.takes)}, {"relays", openferry::name_of(settings_.relays)}, {"inbox", inbox()}, {"at", settings_.at}};
    std::size_t waits = 0;
    {
        const std::scoped_lock held{lock_};
        waits = out_.size();
    }
    out["waiting"] = waits;
    out["names"] = Json::object();
    for (const auto& one : is.nodes)
        if (const auto known = contacts().find(one); known && !known->card().called.empty()) out["names"][one] = known->card().called;
    if (!ferry_) return out;
    const auto stands = ferry_->stands();
    out["kept"] = stands.kept, out["paths"] = stands.paths, out["inboxes"] = stands.inboxes;
    for (const auto& [node, ahead] : stands.clocks) out["clocks"].push_back({{"node", node}, {"ahead", std::chrono::round<std::chrono::seconds>(ahead).count()}});
    for (const auto& [to, why] : stands.why) out["held_up"].push_back({{"to", to}, {"node", why.node}, {"why", why.why}});
    for (const auto& [node, how] : stands.reaches) {
        using enum oferry::Ferry::By;
        Json one {{"node", node}, {"by", how.by == direct ? "direct" : how.by == datagrams ? "datagrams" : "relay"}, {"round", std::chrono::round<std::chrono::milliseconds>(how.round).count()}};
        if (!how.relay.empty()) one["relay"] = how.relay;
        out["reached"].push_back(std::move(one));
    }
    if (door_) out["listens"] = std::format("{}:{}", settings_.listen.substr(0, settings_.listen.rfind(':')), door_->port());
    else if (!no_door_.empty()) out["no_door"] = no_door_;
    out["link"] = link_ && link_->listening();
    return out;
}

std::expected<std::string, Problems> Nodes::whole(std::string_view digest, const std::string& subject) const {
    if (openself::is_digest(digest)) return std::string{digest};
    std::set<std::string> found;
    if (digest.size() >= 4) {
        for (const auto& line : keeper_.matters(subject))
            if (line.digest.starts_with(digest)) found.insert(line.digest);
        for (const auto& s : keeper_.words(subject))
            if (s.digest.starts_with(digest)) found.insert(s.digest);
        for (const auto& task : keeper_.tasks({}))
            if (task.digest.starts_with(digest)) found.insert(task.digest);
    }
    if (found.empty()) return no(std::format("matter {}", digest), "is not there", "luban matter");
    if (found.size() > 1) return no(std::format("matter {}", digest), "may be more than one", "say more of its name");
    return *found.begin();
}

Answer Nodes::say(const Json& with) {
    const auto subject = subject_in(with);
    oanet::Says says {.kind = {}, .in = word(with, "in"), .to = with.value("to", std::vector<std::string>{}), .body = ordered(with.value("body", Json::object())), .parts = {}};
    const auto kind = word(with, "kind");
    says.kind = kind;
    if (!says.in.empty()) {
        const auto is = whole(says.in, subject);
        if (!is) return std::unexpected(is.error());
        says.in = *is;
    }
    if (with.contains("days")) says.good_for = std::chrono::days{std::clamp(with["days"].get<int>(), 1, 90)};
    for (const auto& one : with.value("parts", Json::array())) {
        const auto      digest = word(one, "digest");
        std::error_code none;
        const auto      size = openself::is_digest(digest) ? std::filesystem::file_size(home_.node() / kOwn / digest, none) : 0;
        if (none || !openself::is_digest(digest)) return no("a file", "is not kept here: it is given before it is named");
        says.parts.push_back({word(one, "kind"), size, digest});
    }
    // Who does it again is drawn by a number that nobody knows but whoever gives the matter, and by what came of it, which that one
    // did not know when it was chosen (openanet 5.7).
    std::string number;
    if (const auto draw = says.body.find("draw"); kind == openanet::kind::propose && draw != says.body.end() && draw->is_object()) {
        std::array<std::byte, 32> bytes {};
        if (!os::random::fill(bytes)) return no("who does it again", "cannot be drawn: this system gives no numbers");
        number         = hex_of({reinterpret_cast<const char*>(bytes.data()), bytes.size()});
        (*draw)["of"]  = oanet::wipublic::promised(number);
    }
    if (kind == openanet::kind::close && oself::text_in(says.body, "outcome") == "accepted")
        if (const auto kept = read_file(home_.node() / kDraws / says.in).value_or(std::nullopt)) says.body["nonce"] = *kept;
    const auto made = keeper_.say(subject, std::move(says));
    if (!made) return no(std::format("`{}`", kind), made.error());
    if (!number.empty()) {
        std::error_code ignored;
        std::filesystem::create_directories(home_.node() / kDraws, ignored);
        if (const auto wrote = write_file(home_.node() / kDraws / made->digest, number); !wrote) return no("the number that names who does it again", std::format("was not kept: {}", wrote.error()));
    }
    return Json{{"digest", made->digest}, {"in", made->in.empty() ? made->digest : made->in}};
}

// What is agreed on, and what was said beside it: a word that began nothing stands by itself.
Answer Nodes::matters(const std::string& subject, std::string_view digest) {
    const auto words = keeper_.words(subject);
    const auto line_of = [&](const oanet::Keeper::Line& line) {
        Json one {{"matter", line.digest}, {"with", line.with}, {"state", openanet::name_of(line.matter.state)}, {"about", class_of(line.propose.body)}, {"what", oself::text_in(line.propose.body, "what").value_or("")},
                  {"when", line.propose.when}, {"gives", line.propose.from == subject}};
        if (line.propose.until) one["until"] = *line.propose.until;
        if (!line.matter.why.empty()) one["why"] = line.matter.why;
        if (!line.matter.waits_for.empty()) one["for"] = line.matter.waits_for;
        if (const auto name = here(line.with); !name.empty()) one["who"] = name;
        return one;
    };
    if (digest.empty()) {
        std::vector<Json> out;
        for (const auto& line : keeper_.matters(subject)) {
            out.push_back(line_of(line));
            if (is_outside(line.propose.from) || (!line.matter.why.empty() && is_outside(line.with))) out.back()["outside"] = true;
        }
        for (const auto& s : words) {
            if (!s.in.empty()) continue;    // told with what it is in
            out.push_back({{"matter", s.digest}, {"with", s.from == subject && !s.to.empty() ? s.to.front() : s.from}, {"state", "said"}, {"what", oself::text_in(s.body, "text").value_or("")}, {"when", s.when}, {"gives", s.from == subject}});
            if (is_outside(s.from)) out.back()["outside"] = true;
            if (const auto name = here(out.back()["with"].get<std::string>()); !name.empty()) out.back()["who"] = name;
        }
        std::ranges::stable_sort(out, {}, [](const Json& one) { return one["when"].get<std::int64_t>(); });
        return Json(std::move(out));
    }
    const auto is = whole(digest, subject);
    if (!is) return std::unexpected(is.error());
    Json out {{"matter", *is}};
    for (const auto& line : keeper_.matters(subject))
        if (line.digest == *is) out.update(line_of(line));
    auto said = keeper_.said_in(*is);
    // Whoever gives it is told all, and any other what they have a part in, or what everybody may know.
    if (!said.empty() && said.front().from != subject)
        std::erase_if(said, [&](const Statement& s) { return s.from != subject && !std::ranges::contains(s.to, subject) && !oanet::is_open(s); });
    for (const auto& s : words) {
        if (s.digest != *is && s.in != *is) continue;
        said.insert(std::ranges::find_if(said, [&](const Statement& one) { return one.digest != *is && one.when > s.when; }), s);
    }
    if (said.empty())    // an open task nobody here took
        for (const auto& task : keeper_.tasks({}))
            if (task.digest == *is) said.push_back(task);
    if (said.empty()) return no(std::format("matter {}", is->substr(0, 12)), "is not there", "luban matter");
    if (!out.contains("state")) out.update({{"with", said.front().from}, {"state", said.front().kind == openanet::kind::propose ? "open" : "said"}, {"about", class_of(said.front().body)}, {"what", oself::text_in(said.front().body, "what").value_or("")}, {"when", said.front().when}, {"gives", said.front().from == subject}});
    if (auto who = drawn(said); !who.empty()) out["drawn"] = std::move(who);
    out["said"] = Json::array();
    for (const auto& s : said) {
        Json one {{"digest", s.digest}, {"kind", s.kind}, {"from", s.from}, {"when", s.when}, {"body", plain_json(s.body)}};
        for (const auto& p : s.parts) one["parts"].push_back({{"kind", p.kind}, {"size", p.size}, {"digest", p.digest}});
        if (is_outside(s.from)) out["outside"] = true;
        if (const auto name = here(s.from); !name.empty()) one["who"] = name;
        out["said"].push_back(std::move(one));
    }
    return out;
}

Answer Nodes::record(const std::string& subject) {
    const auto told = keeper_.record_of(subject);
    Json out {{"subject", subject}, {"all", told.all}, {"split", told.split}, {"works", Json::array()}};
    for (const auto& one : told.works) out["works"].push_back({{"work", one.work.digest}, {"when", one.work.when}, {"standing", openanet::name_of(one.standing)}, {"says", plain_json(one.says)}});
    if (is_outside(subject)) out["outside"] = true;
    return out;
}

// Of each who did the matter and had it accepted, who is to do it again, as anybody can tell who has all that was said in it: `name` is
// empty where nobody is, and `broken` says that the number is not the one that was promised.
Json Nodes::drawn(std::span<const Statement> said) const {
    Json out = Json::array();
    const auto draw = said.empty() ? oself::Json{} : said.front().body.value("draw", oself::Json{});
    if (!draw.is_object() || !draw.contains("from") || !draw["from"].is_array()) return out;
    const auto from   = draw["from"] | std::views::filter([](const oself::Json& one) { return one.is_string(); }) | std::views::transform([](const oself::Json& one) { return one.get<std::string>(); }) | std::ranges::to<std::vector>();
    const auto one_in = oself::number_in(draw, "one_in").value_or(1);
    for (const auto& close : said) {
        const auto number = close.kind == openanet::kind::close ? oself::text_in(close.body, "nonce") : std::nullopt;
        if (!number || close.to.empty() || one_in <= 0) continue;
        const Statement* gave = nullptr;
        for (const auto& s : said)
            if (s.kind == openanet::kind::deliver && s.from == close.to.front()) gave = &s;
        if (!gave) continue;
        // What came of it is what the work says, or the one file that was given.
        std::string result = gave->parts.size() == 1 ? gave->parts.front().digest : std::string{};
        for (const auto& w : keeper_.record_of(gave->from).works)
            if (w.work.digest == oself::text_in(gave->body, "work")) result = oself::text_in(w.says, "result").value_or(result);
        if (result.empty()) continue;
        const bool broken = oself::text_in(draw, "of") != oanet::wipublic::promised(*number);
        out.push_back({{"by", gave->from}, {"result", result}, {"name", broken ? std::string{} : oanet::wipublic::draw(*number, result, from, static_cast<std::uint64_t>(one_in))}});
        if (broken) out.back()["broken"] = true;
    }
    return out;
}

// What lies beside the works of one of this system (openanet 5.8), each file's text by its name.
Answer Nodes::place(const std::string& subject) {
    if (!is_here(subject)) return no("what was done in public", "is written down by whoever did it");
    auto       all   = keeper_.place_of(subject);
    const auto cards = ferry_ ? ferry_->cards_of(subject) : card(subject) + card(who().node);
    all.cards        = oself::read_all(cards).value_or(std::vector<Statement>{});
    for (auto& task : keeper_.tasks({}))
        if (task.from == subject) all.tasks.push_back(std::move(task));
    Json out = Json::object();
    for (auto& [name, text] : oanet::wipublic::written(all)) out[name] = std::move(text);
    return out;
}

// What lay beside a work somebody here has: it is known from then on, as far as it is good. All of it came by one neighbour.
Answer Nodes::read_place(const Json& with, const Handles& brought) {
    const auto               names = with.value("names", std::vector<std::string>{});
    oanet::wipublic::Files   files;
    for (std::size_t i = 0; i < std::min(names.size(), brought.size()); ++i)
        if (auto text = read_whole(brought[i], kPlace)) files.emplace(names[i], std::move(*text));
    const auto  there = oanet::wipublic::read_place(files);
    std::size_t cards = 0, tasks = 0;
    for (const auto& s : there.cards) {
        // One that has ended still says where its subject takes letters, which is asked for the newest before anything goes there.
        const auto at = std::min(now(), s.until.value_or(0));
        if (const auto one = oself::read_card(s, at); one && !is_here(one->name())) cards += contacts().take(s.text(), at, kBeside) == oself::Known::Took::anew;
    }
    if (cards != 0) met_some();
    const auto works = keeper_.learn(there);
    // Of what is asked, what is asked of all: anything else that lies there was said to somebody, and comes by a letter or not at all.
    for (const auto& s : there.tasks)
        if (oanet::is_open(s)) tasks += keeper_.take(s.text(), kBeside).transform([](oanet::Took how) { return how == oanet::Took::passed; }).value_or(false);
    return Json{{"cards", cards}, {"works", works}, {"tasks", tasks}};
}

// Others are known than before. Where letters go to those here is settled before this returns: it is in the card that goes with what they
// say next, and whoever has an older one could not answer.
void Nodes::met_some() {
    contacts().save();
    choose_inboxes();
    if (ferry_) ferry_->changed();
    later([this] { send_out(); });
}

// Cards somebody gave to a person here: from then on they are known.
Answer Nodes::meet(const std::string& cards) {
    Json out = Json::array();
    for (const auto& s : oself::read_all(cards).value_or(std::vector<Statement>{})) {
        const auto one = oself::read_card(s, now());
        if (!one) return no("a card", std::format("is not good: {}", openself::name_of(one.error())));
        if (is_here(one->name())) continue;
        if (const auto took = contacts().take(s.text(), now()); !took) return no("a card", std::format("is not taken: {}", openself::name_of(took.error())));
        out.push_back({{"name", one->name()}, {"called", one->called}, {"is", openself::name_of(one->keys.subject())}});
    }
    if (out.empty()) return no("what was given", "has no card in it");
    met_some();
    return out;
}

// A file beneath one of the two directories there are for those that go with a statement, named by its digest: of this system, or
// from others. It is written as it comes, and is there whole or not at all.
std::expected<std::string, std::string> Nodes::write_down(const char* where, const std::function<std::expected<void, std::string>(const std::function<bool(std::string_view)>&)>& from) {
    std::error_code ignored;
    const auto      in = home_.node() / where;
    std::filesystem::create_directories(in, ignored);
    const auto      beside = in / std::format(".{:08x}{:08x}", std::random_device{}(), std::random_device{}());
    sha256::Hasher  digest;
    std::uint64_t   size = 0;
    std::ofstream   out{beside, std::ios::binary};
    const auto      came = from([&](std::string_view piece) {
        if ((size += piece.size()) > kPart || !out.write(piece.data(), static_cast<std::streamsize>(piece.size()))) return false;
        digest.update(piece.data(), piece.size());
        return true;
    });
    out.close();
    const auto fails = [&](std::string why) { return std::filesystem::remove(beside, ignored), std::unexpected(std::move(why)); };
    if (size > kPart) return fails(std::format("is larger than the {} MiB that go with a statement", kPart >> 20));
    if (!came) return fails(came.error());
    if (!out) return fails("cannot be kept: there may be no room");
    auto name = digest.hex_digest();
    // Whoever is told its name may forget the file.
    if (const auto stays = mcpplibs::os::fs::sync(beside); !stays) return fails(std::format("cannot be kept: {}", stays.error().message()));
    std::filesystem::rename(beside, in / name, ignored);
    if (!ignored) static_cast<void>(mcpplibs::os::fs::sync(in));
    return ignored ? fails(std::format("cannot be kept: {}", ignored.message())) : std::expected<std::string, std::string>{std::move(name)};
}

// A file somebody here is about to name.
Answer Nodes::keep(const Handles& brought) {
    if (brought.size() != 1) return no("a file", "is given as a handle beside the question");
    std::uint64_t   all = 0;
    std::error_code none;
    for (const auto& one : std::filesystem::directory_iterator{home_.node() / kOwn, none}) all += one.file_size(none);
    if (all > kRoom) return no("a file", std::format("is not kept: there are {} MiB of them already", all >> 20), "what goes with a statement is forgotten after ninety days");
    auto digest = write_down(kOwn, [&](const auto& into) { return read_through(brought.front(), into); });
    if (!digest) return no("a file", digest.error(), "a package, or a repository, and its digest in the words");
    return Json{{"digest", *digest}, {"size", std::filesystem::file_size(home_.node() / kOwn / *digest, none)}};
}

// One that goes with a statement: it is of somebody here, or it is had from whoever said it, and is from outside then.
Answer Nodes::part(const Json& with, Handles& out) {
    const auto digest = word(with, "digest");
    if (!openself::is_digest(digest)) return no("a file", "is named by its digest");
    const auto give = [&](const char* where) -> std::optional<Answer> {
        auto file = to_be_read(home_.node() / where / digest);
        if (!file) return std::nullopt;
        out.push_back(std::move(*file));
        return Json{{"digest", digest}, {"outside", where != kOwn}};
    };
    if (auto own = give(kOwn)) return std::move(*own);
    if (auto had = give(kTheirs)) return std::move(*had);
    if (!ferry_) return no(digest.substr(0, 12), "is not here");
    const auto known = ferry_->ask(word(with, "from"));
    const auto reach = known ? oferry::read_reach(known->card().statement.body, now()) : oferry::Result<oferry::Reach>{std::unexpected(openferry::Fault::closed)};
    if (!reach) return no(digest.substr(0, 12), "is not to be had: whoever said it is not known here");
    std::string why = "is not to be had: nobody says where it is", help;
    for (const auto& node : reach->inbox) {
        // It lies at a node of whose it is; another that takes their letters has none of it.
        if (const auto one = contacts().find(node); one && one->card().answers != known->card().answers) continue;
        const auto came = write_down(kTheirs, [&](const auto& into) { return ferry_->fetch(node, digest, kPart, into); });
        if (came) {
            if (auto had = give(kTheirs)) return std::move(*had);
            continue;
        }
        const bool apart = came.error() == openferry::no::away;
        why  = apart ? "is not to be had now: neither of the two nodes can be come to from the other, and none that both reach joins them" : std::format("is not to be had: {}", came.error());
        help = apart ? "luban node set --listen <ADDRESS> --at <ADDRESS>, at one of the two; or --relays related, at a node both reach" : "";
    }
    return no(digest.substr(0, 12), why, help);
}

// Those that nobody looked at for as long as a statement may be good for.
void Nodes::forget_files() {
    std::error_code none;
    const auto      until = std::filesystem::file_time_type::clock::now() - kKeeps;
    for (const auto* where : {kOwn, kTheirs, kDraws})
        for (const auto& one : std::filesystem::directory_iterator{home_.node() / where, none})
            if (one.last_write_time(none) < until) std::filesystem::remove(one.path(), none);
}

Answer Nodes::answer(std::string_view asked, const Json& with, const Handles& brought, Handles& out) {
    if (asked == "hello") return nothing();
    // Somebody of this system asks, who may have made that one a moment ago.
    if (const auto subject = word(with, "subject"); !subject.empty() && !who().subjects.contains(subject)) forget_who();
    if (asked == "node") return shown();
    if (asked == "node-meet") return meet(word(with, "cards"));
    if (asked == "pair") return pair(with);
    if (asked == "card") {
        const auto is   = who();
        const auto name = with.value("owner", false) ? is.owner : word(with, "subject").empty() ? is.node : word(with, "subject");
        auto       text = ferry_ ? ferry_->cards_of(name) : card(name);
        // Of the owner or of an agent, with that of this node: whoever has the first is to find where it is.
        if (!ferry_ && name != is.node) text += card(is.node);
        return text.empty() ? Answer{no("the card", "is of nobody here")} : Answer{Json{{"cards", text}}};
    }
    if (asked == "changed") {
        forget_who();
        // Whoever says it is theirs, and is now its owner: what others said of the kind is for nobody.
        std::error_code none;
        bool            joined = false;
        for (const auto& one : std::filesystem::directory_iterator{home_.node() / kUnjoined, none}) {
            const auto all = oself::read_all(read_file(one.path()).value_or(std::nullopt).value_or("")).value_or(std::vector<Statement>{});
            joined = joined || (all.size() == 2 && is_of_domain(all.front().text(), all.back().text()));
        }
        if (joined) std::filesystem::remove_all(home_.node() / kUnjoined, none);
        if (ferry_) ferry_->changed();
        seeks();
        later([this] {
            choose_inboxes();
            tell_domain();
            send_out();
        });
        return nothing();
    }
    if (asked == "say") return say(with);
    if (asked == "matters") return matters(subject_in(with), word(with, "matter"));
    if (asked == "tasks") {
        Json out = Json::array();
        for (const auto& s : keeper_.tasks(words_of(word(with, "about")))) out.push_back({{"matter", s.digest}, {"from", s.from}, {"about", class_of(s.body)}, {"what", oself::text_in(s.body, "what").value_or("")}, {"when", s.when}, {"until", s.until.value_or(0)}, {"outside", is_outside(s.from)}});
        return out;
    }
    if (asked == "matter-keep") return keep(brought);
    if (asked == "matter-part") return part(with, out);
    if (asked == "record") return record(subject_in(with));
    if (asked == "place") return place(subject_in(with));
    if (asked == "place-read") return read_place(with, brought);
    if (asked == kReach) return no("this node", "has to do with no others", "luban node set");
    if (asked == "path") {
        const auto name = word(with, "node");
        if (!ferry_) return no("this node", "has to do with no others", "luban node set");
        if (!contacts().find(name)) static_cast<void>(ferry_->ask(name));
        auto way = ferry_->open(name, openferry::For::bus);
        const auto it = std::format("node {}", name.substr(0, 12));
        if (!way && way.error() == openferry::no::unknown) return no(it, "lets nobody do anything there from another node", "there: luban node set --lets domain");
        if (!way && way.error() == openferry::no::clock) return no(it, "has another time than this node, and neither lets the other in", "luban node    whose clock is how far apart; set the one that is wrong");
        if (!way) return no(it, std::format("is not to be reached: {}", way.error()));
        std::thread([this, at = word(with, "at"), way = std::move(*way)] { static_cast<void>(pass_on(home_, at, *way)); }).detach();
        return nothing();
    }
    if (asked == "known") {
        const auto name = subject_in(with);
        const auto is   = known(name);
        Json out {{"name", name}, {"known", is.has_value()}};
        if (!is) return out;
        if (is_outside(name)) out["outside"] = true;    // what they call themselves is their word
        out["card"]   = is->card().statement.text();
        out["called"] = is->card().called, out["answers"] = is->card().answers, out["is"] = openself::name_of(is->card().keys.subject()), out["here"] = is_here(name), out["split"] = is->split().has_value();
        out["reached"] = is_here(name) || oferry::read_reach(is->card().statement.body, now()).transform([](const oferry::Reach& r) { return !r.inbox.empty() || !r.at.empty(); }).value_or(false);
        return out;
    }
    const auto subject = subject_in(with);
    auto       body    = with;
    for (const char* name : {"subject", "agent", "asks", "hidden", "name"}) body.erase(name);
    if (asked == "did") {
        const auto made = keeper_.did(subject, ordered(body), with.value("hidden", false), oself::sha256(std::format("{}{}{}", std::random_device{}(), std::random_device{}(), std::random_device{}())).substr(0, 32));
        if (!made) return no("a work", made.error());
        return Json{{"work", made->digest}, {"n", oself::number_in(made->body, "n").value_or(0)}};
    }
    std::optional<openanet::Found> found;
    if (const auto it = std::ranges::find(openanet::found, word(with, "found")); it != std::end(openanet::found)) found = static_cast<openanet::Found>(it - std::begin(openanet::found));
    const auto made = keeper_.attest(subject, word(with, "work"), word(with, "says"), found);
    if (!made) return no("what is said of a work", made.error());
    return Json{{"digest", made->digest}};
}

// Each question on a thread of its own: some go to other nodes.
void Nodes::attend(xbus::Call call, std::string_view asked) {
    ++attending_;
    asked_ = Clock::now().time_since_epoch().count();
    std::thread([this, call = std::move(call), asked]() mutable {
        const auto brought = call.take_handles();
        Handles    out;
        const auto said = answered(call.body(), [&](const Json& with) { return answer(asked, with, brought, out); });
        answer_call(call, said, std::move(out));
        asked_ = Clock::now().time_since_epoch().count();
        --attending_;
    }).detach();
}

void Nodes::run(Over& over) {
    std::vector<std::string> offered;
    std::vector<std::string_view> asks {std::from_range, kAsks};    // `hello` last: who hears that may ask for the rest
    if (!settings_.on) asks.insert(asks.begin(), kReach);
    for (const auto asked : asks) {
        offered.push_back(std::format("nodes/{}", asked));
        static_cast<void>(node_->offer(offered.back(), {}, [this, asked](xbus::Call call) { attend(std::move(call), asked); }));
    }
    static_cast<void>(node_->offer(kIsOver, {}, [&over](xbus::Call call) { answer_call(call, nothing()), over.say(); }));
    std::optional<Clock::time_point> looked;    // no time is before all: a computer that was just switched on has none
    do {
        if (looked && Clock::now() - *looked < kSees) continue;
        looked = Clock::now();
        look();
    } while (!over.within(kTick) && (settings_.on || attending_ > 0 || Clock::now().time_since_epoch() - Clock::duration{asked_.load()} < kIdle));
    node_->withdraw(kIsOver);
    for (const auto& name : offered | std::views::reverse) node_->withdraw(name);
    std::this_thread::sleep_for(50ms);
    for (const auto until = Clock::now() + kGoing; attending_ > 0 && Clock::now() < until;) std::this_thread::sleep_for(5ms);
    node_->close();
}

}  // namespace

std::expected<void, std::string> serve_the_nodes(const Home& home, Over& over, const std::optional<std::string>& text, std::string held) {
    auto settings = text ? read_node_settings(*text) : std::expected<Node_settings, Problems>{Node_settings{}};
    if (!settings) return std::unexpected(std::format("{}: {}", settings.error().front().where, settings.error().front().what));
    auto node = xbus::Node::connect({.name = "luban-nodes", .router = name_in(home.node() / "door"), .telemetry = false, .patient = true});
    if (!node) return std::unexpected(node.error());
    auto& all = *new Nodes(home, std::move(*node), std::move(*settings), std::move(held));    // of threads that go with the program
    all.run(over);
    return {};
}

}  // namespace luban

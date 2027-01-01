// luban.service.runs.subjects: who speaks for this system: its owner, its node and its agents, each by keys that are kept here
// (luban.service.runs.keys) and given to nobody. Two others ask for what they sign. The service of the agents is this system's own.
// That of the nodes reads what strangers write, and is let less: what a node has to say, cards as they are made here, and what one
// of the others says only where the agents' service said just before what is to come: that is signed, once, and nothing else.
export module luban.service.runs.subjects;

import std;
export import luban.home;
export import luban.ipc.client;

export namespace luban {

class Subjects {
public:
    explicit Subjects(const Home& home);
    ~Subjects();

    // Whether this is asked here. What is asked beneath `node-` is asked by the service of the nodes, all else by luban itself for
    // whoever may.
    static bool                              answers(std::string_view asked);
    static std::span<const std::string_view> asked();
    Answer      answer(std::string_view asked, const Json& with);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace luban

module :private;

import luban.journal;
import luban.oanet.matter;
import luban.oferry.contacts;
import luban.service.nodes.settings;
import luban.service.runs.keys;

namespace luban {

namespace {

using namespace std::chrono_literals;
using oself::KeyLine;
using oself::Statement;

constexpr std::string_view kAsked[] = {"sign", "permit", "subject-new", "subject-next", "subject-gone", "key-out", "key-in", "who", "node-add", "node-rm", "node-join", "node-set",
                                       "node-who", "node-card", "node-sign", "node-open", "node-domain"};
constexpr std::string_view kOwner = "owner", kNode = "node", kDomain = "domain", kCard = ".card";
constexpr std::pair<std::string_view, std::string_view> kNotTheOwners {"the nodes of its owner", "are said by the owner alone, whose key is at another node"};
constexpr auto             kLets = 15s;                      // between that it is said that something is to come, and that it does
constexpr auto             kGood = std::chrono::days{30};    // a card, which is another before half of that is over

std::unexpected<Problems> no(std::string where, std::string what, std::string help = {}) { return std::unexpected(Problems{{std::move(where), std::move(what), std::move(help)}}); }
std::string word(const Json& with, const char* name) { return with.value(name, std::string{}); }
std::string short_of(std::string_view name) { return std::string{name.substr(0, 12)}; }

// What the service of the nodes adds to what somebody says: the number of a work; of one that is not public that alone, and what it is
// a digest of; and the number by which it is told who does something again.
constexpr std::string_view kAdds[] = {"n", "nonce"}, kHides[] = {"n", "private", "of"};
constexpr std::string_view kOfTheQuestion[] = {"subject", "agent", "asks", "hidden", "name"};

// Whether a statement is the one that was to come: to whom, what it says and what goes with it are as they were said, and nothing is
// there beside that but what may be.
bool is_what_was_said(const Json& line, std::string_view in, const Json& what) {
    const auto names = [](const Json& of, const char* name) { return of.contains(name) ? of[name].get<std::vector<std::string>>() : std::vector<std::string>{}; };
    // To whom a step of a matter goes is said by what was proposed, and may be told beside.
    const auto to = names(line, "to"), meant = names(what, "to");
    if (!std::ranges::all_of(meant, [&](const std::string& one) { return std::ranges::contains(to, one); }) || (in.empty() && to.size() != meant.size())) return false;
    const auto files = [](const Json& of) {
        std::vector<std::pair<std::string, std::string>> out;
        for (const auto& one : of.value("parts", Json::array())) out.emplace_back(one.value("kind", ""), one.value("digest", ""));
        return out;
    };
    if (files(line) != files(what)) return false;
    auto       said   = line.value("body", Json::object());
    const auto wanted = what.value("body", Json::object());
    const bool hidden = what.value("hidden", false);
    if (const auto draw = said.find("draw"); draw != said.end() && draw->is_object()) draw->erase("of");    // the promise of a number (openanet 5.7)
    if (hidden && !said.value("private", false)) return false;
    for (auto it = said.begin(); it != said.end(); ++it)
        if (hidden ? !std::ranges::contains(kHides, it.key()) : wanted.contains(it.key()) ? wanted[it.key()] != *it : !std::ranges::contains(kAdds, it.key())) return false;
    if (hidden) return true;
    for (auto it = wanted.begin(); it != wanted.end(); ++it)
        if (!said.contains(it.key()) && !it->is_null() && *it != "" && !std::ranges::contains(kOfTheQuestion, it.key())) return false;
    return true;
}

// The cards at the beginning of a text; none where one of them is not good.
std::vector<oself::Card> cards_in(std::string_view text) {
    std::vector<oself::Card> out;
    for (auto& s : oself::read_all(text).value_or(std::vector<Statement>{})) {
        if (s.kind != openself::kind::card) break;
        auto card = oself::read_card(std::move(s), now());
        if (!card) return {};
        out.push_back(std::move(*card));
    }
    return out;
}

}  // namespace

struct Subjects::Impl {
    struct Permit {
        std::string                           subject, kind, in;
        Json                                  what;    // to whom, what it says, and the files that go with it
        std::chrono::steady_clock::time_point until;
        bool                                  used { false };
    };
    // The nodes of one owner, as they said it last (openferry 2.3). `admin`, `primary`: one of them, or empty.
    struct Domain {
        std::uint64_t            n { 0 };
        std::vector<std::string> nodes;
        std::string              secret, text, admin, primary;
    };

    explicit Impl(const Home& its_home) : home(its_home), keys(its_home, its_home.root == std::filesystem::path{its_home.person_home} / ".luban") {}

    Home                home;
    Keys                keys;
    std::mutex          lock;    // of what follows, and of the files beside the keys
    std::vector<Permit> permits;

    void noted(std::string_view what, std::string_view subject) const {
        luban::journal::append(home.journal(), {.kind = luban::journal::Kind::Perm, .ts = {}, .fields = {{"what", what}, {"subject", subject}}});
    }

    // The one of that name, made where there is none yet.
    std::expected<std::string, Problems> the(std::string_view which, openself::Subject is) {
        const auto file = home.keys() / which;
        const auto text = read_file(file);
        if (!text) return no(file.string(), std::format("cannot be read: {}", text.error()));
        if (*text) return std::string{**text};
        const auto line = keys.begin(is, {});
        if (!line) return std::unexpected(line.error());
        const auto name = KeyLine::read(*line)->name();
        if (const auto wrote = write_file(file, name); !wrote) return no(file.string(), std::format("cannot be written: {}", wrote.error()));
        noted("a subject was made", name);
        return name;
    }
    std::expected<std::string, Problems> owner() { return the(kOwner, openself::Subject::person); }
    std::expected<std::string, Problems> node() { return the(kNode, openself::Subject::node); }

    static std::optional<Domain> domain_in(const Statement& s) {
        const auto n     = oself::number_in(s.body, "n");
        const auto secret = oself::text_in(s.body, "secret");
        const auto nodes = s.body.find("nodes");
        if (s.kind != openferry::kind::domain || !n || *n == 0 || !secret || !oself::bytes32(*secret) || nodes == s.body.end() || !nodes->is_array()) return std::nullopt;
        Domain out {.n = static_cast<std::uint64_t>(*n), .nodes = {}, .secret = *secret, .text = s.text()};
        for (const auto& one : *nodes) {
            if (!one.is_string() || !openself::is_name(one.get_ref<const std::string&>())) return std::nullopt;
            out.nodes.push_back(one.get<std::string>());
        }
        for (auto [name, into] : {std::pair{"admin", &out.admin}, {"primary", &out.primary}})
            if (const auto one = oself::text_in(s.body, name); one && std::ranges::contains(out.nodes, *one)) *into = *one;
        return out;
    }
    std::optional<Domain> domain() {
        const auto text = keys.get(kDomain);
        const auto s    = text ? oself::read(*text) : oself::Result<Statement>{std::unexpected(openself::Fault::malformed)};
        return s ? domain_in(*s) : std::nullopt;
    }
    // Said by the owner, whose key is here: so it is from now on. One of the two that is no node of theirs any more is none.
    std::expected<Domain, Problems> say(const Domain& now_) {
        const auto owner = this->owner();
        if (!owner) return std::unexpected(owner.error());
        if (!keys.has(*owner)) return no(std::string{kNotTheOwners.first}, std::string{kNotTheOwners.second}, "luban node, there");
        const auto  before = domain();
        oself::Json body {{"n", before ? before->n + 1 : 1}, {"nodes", now_.nodes}, {"secret", now_.secret}};
        for (const auto& [name, one] : {std::pair{"admin", &now_.admin}, {"primary", &now_.primary}})
            if (std::ranges::contains(now_.nodes, *one)) body[name] = *one;
        auto made = signed_as(*owner, {.kind = std::string{openferry::kind::domain}, .from = *owner, .when = now(), .body = std::move(body)});
        if (!made) return std::unexpected(made.error());
        if (const auto kept = keys.put(kDomain, made->text()); !kept) return std::unexpected(kept.error());
        auto is = *domain_in(*made);
        for (const auto& [name, was, one] : {std::tuple{"admin", before ? before->admin : "", is.admin}, {"primary", before ? before->primary : "", is.primary}})
            if (was != one) noted(one.empty() ? std::format("no node is the {} of the owner's any more", name) : std::format("a node is the {} of the owner's", name), one.empty() ? was : one);
        return is;
    }

    std::expected<Statement, Problems> signed_as(const std::string& subject, Statement what) {
        Problems   why;
        auto       made = oself::signed_by(std::move(what), {.key = {}, .sign = [&](std::string_view text) {
            const auto is = keys.sign(subject, text);
            if (!is) why = is.error();
            return is ? is->signature : std::string{};
        }});
        if (!made) return std::unexpected(why.empty() ? Problems{{short_of(subject), "cannot sign that", {}}} : std::move(why));
        return std::move(*made);
    }

    // What a subject says of itself, signed anew when it is another or half of its time is over. `at`: where the node is; `takes`:
    // the nodes that take letters for those here.
    std::expected<std::string, Problems> card(const std::string& name, const Json& at, const std::vector<std::string>& takes) {
        const auto all  = keys.all();
        const auto self = std::ranges::find(all, name, &Keys::Who::name);
        if (self == all.end()) return no(short_of(name), "is no subject of this system");
        const auto settings = node_settings(home);
        const auto owner = this->owner(), node = this->node();
        const auto seal  = keys.seal(name);
        const auto line  = KeyLine::read(keys.line(name));
        if (!settings) return std::unexpected(settings.error());
        if (!owner || !node || !seal) return std::unexpected((!owner ? owner : node).error_or(seal ? Problems{} : seal.error()));
        if (!line) return no(short_of(name), "has no keys that read");
        oself::Says says {.n = 1, .called = self->is == openself::Subject::node ? settings->called : self->called, .answers = name == *owner ? std::string{} : *owner, .introduce = settings->introduce,
                          .more = {{"seal", {{"key", seal->key}, {"until", seal->until}}}}};
        std::vector<std::string> inbox {*node};
        inbox.append_range(takes | std::views::filter([&](const std::string& one) { return one != *node && openself::is_name(one); }));
        if (name != *node || inbox.size() > 1) says.more["inbox"] = inbox;
        if (name == *node && at.is_array() && !at.empty()) says.more["at"] = oself::Json::parse(at.dump());
        const auto file = home.keys() / (name + std::string{kCard});
        const auto last = oself::read_card(read_file(file).value_or(std::nullopt).value_or(""), 0).or_else([&](auto) { return oself::Result<oself::Card>{std::unexpected(openself::Fault::malformed)}; });
        if (last) {
            says.n = last->n + 1;
            // A node that was turned off has no settings any more. Those who know it know it by the name it had.
            if (self->is == openself::Subject::node && !settings->on) says.called = last->called;
            const auto part = [](const oself::Json& of, const char* one) { const auto it = of.find(one); return it == of.end() ? oself::Json{} : oself::Json(*it); };
            const bool same = last->called == says.called && last->answers == says.answers && last->introduce == says.introduce && last->keys.text() == line->text()
                           && std::ranges::all_of(std::array{"seal", "inbox", "at"}, [&](const char* one) { return part(last->statement.body, one) == part(says.more, one); });
            // One of a time to come was made while the clock was ahead.
            const bool anew = last->statement.when > now() + openself::apart.count() || last->statement.until.value_or(0) - now() <= std::chrono::milliseconds{kGood}.count() / 2;
            if (same && !anew) return last->statement.text();
        }
        Problems   why;
        const auto made = oself::write_card(*line, says, now(), kGood, {.key = {}, .sign = [&](std::string_view text) {
            const auto is = keys.sign(name, text);
            if (!is) why = is.error();
            return is ? is->signature : std::string{};
        }});
        if (!made) return std::unexpected(why.empty() ? Problems{{short_of(name), "cannot sign its card", {}}} : std::move(why));
        if (const auto wrote = write_file(file, made->text()); !wrote) return no(file.string(), std::format("cannot be written: {}", wrote.error()));
        return made->text();
    }

    // Whether that was said to come, which is so once. Who has as many deliveries as they take tells the others so in the same breath
    // (openanet 4.2), and may as long as that lasts.
    bool lets(const std::string& subject, std::string_view kind, std::string_view in, const Json& line) {
        const auto at = std::chrono::steady_clock::now();
        std::erase_if(permits, [&](const Permit& p) { return p.until < at; });
        const bool rest = kind == openanet::kind::close && line.value("body", Json::object()) == Json{{"outcome", "failed"}, {"why", "taken"}};
        const auto it   = std::ranges::find_if(permits, [&](const Permit& p) {
            return p.subject == subject && p.kind == kind && p.in == in && (p.used ? rest : is_what_was_said(line, in, p.what));
        });
        if (it == permits.end()) return false;
        it->used = true;
        return true;
    }

    // What the service of the nodes may have signed: how a node proves who it is, that it is here where letters for those of this
    // system go; anything else as it was said to come. All of it now: one that is for later would be good when nobody asks.
    Answer sign_for_the_node(const std::string& subject, const std::string& text) {
        const auto line = text.starts_with(openself::signed_as) ? oself::read_object(std::string_view{text}.substr(openself::signed_as.size())) : oself::Json{};
        if (!line.is_object() || oself::text_in(line, "from") != subject) return no("what is to be signed", "is no statement of that one");
        const auto when = oself::number_in(line, "when").value_or(0), until = oself::number_in(line, "until").value_or(when);
        if (std::abs(when - now()) > openself::apart.count()) return no("what is to be signed", "is not of now");
        const auto node = this->node();
        if (!node) return std::unexpected(node.error());
        const auto kind = oself::text_in(line, "kind").value_or(""), in = oself::text_in(line, "in").value_or("");
        const auto body = line.find("body");
        // Of a path as such: one inside of it that is for the bus is between programs that are trusted with more (openferry 5.6).
        const bool short_one = until - when <= openferry::proves.count();
        const bool its_own   = short_one && subject == *node && kind == openferry::kind::path && body != line.end() && !body->contains("for");
        const bool fetches   = short_one && kind == openferry::kind::takes && body != line.end() && oself::text_in(*body, "node") == *node;
        if (!its_own && !fetches && !lets(subject, kind, in, Json::parse(line.dump(-1, ' ', false, oself::Json::error_handler_t::replace))))
            return no(std::format("a `{}` of {}", kind, short_of(subject)), "was asked for by nobody here");
        return keys.sign(subject, text).transform([](const Keys::Signed& s) { return Json{{"key", s.key}, {"signature", s.signature}}; });
    }

    Answer about(std::string_view asked, const Json& with);
    Answer nodes(std::string_view asked, const Json& with);
};

Subjects::Subjects(const Home& home) : impl_(std::make_unique<Impl>(home)) {}
Subjects::~Subjects() = default;

std::span<const std::string_view> Subjects::asked() { return kAsked; }
bool Subjects::answers(std::string_view asked) { return std::ranges::contains(kAsked, asked); }

Answer Subjects::answer(std::string_view asked, const Json& with) {
    const std::scoped_lock held{impl_->lock};
    return asked.starts_with("node-") ? impl_->nodes(asked, with) : impl_->about(asked, with);
}

// Asked by luban itself.
Answer Subjects::Impl::about(std::string_view asked, const Json& with) {
    const auto subject = word(with, "subject");
    if (asked == "sign") return keys.sign(subject, word(with, "text")).transform([](const Keys::Signed& s) { return Json{{"key", s.key}, {"signature", s.signature}}; });
    if (asked == "permit") {
        // The owner is meant where nobody is named.
        const auto who = subject.empty() ? owner() : std::expected<std::string, Problems>{subject};
        if (!who) return std::unexpected(who.error());
        permits.push_back({.subject = *who, .kind = word(with, "kind"), .in = word(with, "in"), .what = with.value("what", Json::object()), .until = std::chrono::steady_clock::now() + kLets});
        return Json{{"subject", *who}};
    }
    if (asked == "who") {
        Json out = Json::array();
        for (const auto& one : keys.all()) out.push_back({{"name", one.name}, {"called", one.called}, {"is", openself::name_of(one.is)}});
        return out;
    }
    if (asked == "subject-new") {
        const auto is = openself::subject(subject);
        if (!is) return no("a new subject", std::format("is no `{}`", subject));
        const auto line = keys.begin(*is, word(with, "called"), oself::read_object(with.value("more", Json::object()).dump()));
        if (!line) return std::unexpected(line.error());
        noted("a subject was made", KeyLine::read(*line)->name());
        return Json{{"keys", *line}};
    }
    if (asked == "subject-next") {
        const auto line = keys.next(word(with, "keys"), with.value("holds", std::vector<std::string>{}));
        if (!line) return std::unexpected(line.error());
        noted("a subject has its next key", KeyLine::read(*line)->name());
        return Json{{"keys", *line}};
    }
    if (asked == "subject-gone") {
        keys.forget(subject);
        std::error_code none;
        if (openself::is_name(subject)) std::filesystem::remove(home.keys() / (subject + std::string{kCard}), none);
        noted("a subject is gone", subject);
        return nothing();
    }
    if (asked == "key-out") {
        // Where it `stays`, whoever asks takes it out once it is written down elsewhere.
        const bool stays = with.value("stays", false);
        const auto key   = stays ? keys.promised(subject) : keys.take_out(subject);
        if (!key) return std::unexpected(key.error());
        if (stays) return Json{{"key", *key}};
        noted("the next key of a subject was taken out", subject);
        return Json{{"key", *key}};
    }
    if (const auto done = keys.bring(word(with, "keys"), word(with, "key"), word(with, "called")); !done) return std::unexpected(done.error());
    return nothing();
}

// The nodes of one owner, as a person says it; and what the service of the nodes needs.
Answer Subjects::Impl::nodes(std::string_view asked, const Json& with) {
    const auto node = this->node();
    if (!node) return std::unexpected(node.error());
    if (asked == "node-who") {
        const auto owner = this->owner();
        if (!owner) return std::unexpected(owner.error());
        auto domain = this->domain();
        // One alone is all there are; and one that was left out by its owner is of none.
        if (!domain && keys.has(*owner)) {
            auto one = say({.nodes = {*node}, .secret = oself::hex(made())});
            if (!one) return std::unexpected(one.error());
            domain = std::move(*one);
        }
        Json subjects = about("who", Json::object()).value_or(Json::array());
        Json out {{"node", *node}, {"owner", *owner}, {"subjects", std::move(subjects)}, {"kept", keys.kept() == Keys::Kept::store ? "in the system's store" : "in a file of this home"}};
        if (domain && std::ranges::contains(domain->nodes, *node)) out["domain"] = {{"n", domain->n}, {"nodes", domain->nodes}, {"secret", domain->secret}, {"text", domain->text}, {"admin", domain->admin}, {"primary", domain->primary}};
        return out;
    }
    if (asked == "node-card") return card(word(with, "subject"), with.value("at", Json::array()), with.value("inbox", std::vector<std::string>{})).transform([](std::string text) { return Json{{"card", std::move(text)}}; });
    if (asked == "node-sign") return sign_for_the_node(word(with, "subject"), word(with, "text"));
    if (asked == "node-open") {
        auto bytes = bytes_in(word(with, "bytes"));
        if (!bytes) return no("a letter", "does not read");
        const oferry::Letter letter {.to = word(with, "to"), .until = 0, .key = word(with, "key"), .size = bytes->size(), .bytes = std::move(*bytes)};
        const auto text = keys.open(letter);
        return text ? Answer{Json{{"text", hex_of(*text)}}} : Answer{no("a letter", "was sealed with a key that is no more")};
    }
    if (asked == "node-set") {
        const auto file = home.node_settings();
        const auto text = read_file(file);
        if (!text) return no(file.string(), std::format("cannot be read: {}", text.error()));
        std::error_code none;
        if (with.value("off", false)) {
            std::filesystem::remove(file, none);
            return nothing();
        }
        auto words = with.value("words", std::map<std::string, std::vector<std::string>>{});
        // Two are said of all nodes, by their owner, and not of this one.
        std::optional<Domain> all;
        for (const auto* name : {"admin", "primary"}) {
            const auto said = words.extract(name);
            if (said.empty()) continue;
            if (!all) all = domain().value_or(Domain{.nodes = {*node}, .secret = oself::hex(made())});
            auto& into = std::string_view{name} == "admin" ? all->admin : all->primary;
            into       = said.mapped().empty() ? std::string{} : said.mapped().back();
            if (!into.empty() && !std::ranges::contains(all->nodes, into)) return no(std::format("`{}`", into), "is none of the owner's nodes", "luban node");
        }
        if (all) {
            if (const auto owner = this->owner(); !owner || !keys.has(*owner)) return no(std::string{kNotTheOwners.first}, std::string{kNotTheOwners.second}, "luban node, there");
            if (words.empty()) {
                const auto said = say(*all);
                if (!said) return std::unexpected(said.error());
                return Json{{"settings", read_node_settings(text->value_or("")).transform([](const Node_settings& s) { return s.print; }).value_or("")}, {"domain", said->n}};
            }
        }
        auto anew = text->value_or("");
        for (const auto& [name, values] : words) {
            auto next = with_setting(anew, name, values);
            if (!next) return no(file.string(), "does not read", "put it right, or `luban node set --off` and begin again");
            anew = std::move(*next);
        }
        const auto reads = read_node_settings(anew);
        if (!reads) return std::unexpected(reads.error());
        if (const auto wrote = write_file(file, anew); !wrote) return no(file.string(), std::format("cannot be written: {}", wrote.error()));
        Json out {{"settings", reads->print}};
        if (all) {
            const auto said = say(*all);
            if (!said) return std::unexpected(said.error());
            out["domain"] = said->n;
        }
        return out;
    }
    if (asked == "node-domain") {
        // From the owner of this node, whom a person named here, and later than what is known.
        const auto owner = this->owner();
        const auto cards = cards_in(word(with, "cards"));
        const auto by    = std::ranges::find(cards, owner.value_or(""), [](const oself::Card& c) { return c.name(); });
        if (!owner || by == cards.end()) return no("the nodes of its owner", "were said by somebody else");
        const auto good = oself::check(word(with, "text"), &by->keys, now());
        const auto is   = good ? domain_in(*good) : std::nullopt;
        if (!is) return no("the nodes of its owner", "do not read");
        if (const auto known = domain(); known && known->n >= is->n) return Json{{"anew", false}};
        if (const auto kept = keys.put(kDomain, is->text); !kept) return std::unexpected(kept.error());
        noted("the nodes of the owner are others", *owner);
        return Json{{"anew", true}};
    }
    if (asked == "node-join") {
        const auto cards = cards_in(word(with, "cards"));
        const auto owner = this->owner();
        if (!owner) return std::unexpected(owner.error());
        if (cards.empty() || cards.front().keys.subject() != openself::Subject::person) return no("what was given", "is no card of an owner", "luban node card --owner, at a node of theirs");
        if (cards.front().name() == *owner) return Json{{"owner", *owner}};
        if (const auto known = domain(); known && known->nodes.size() > 1) return no("this node", "is of an owner with other nodes already", "take it out there first: luban node rm");
        if (const auto wrote = write_file(home.keys() / kOwner, cards.front().name()); !wrote) return no("this node", std::format("cannot be given to them: {}", wrote.error()));
        std::error_code none;
        std::filesystem::remove(home.keys() / kDomain, none);
        noted("this node is another owner's", cards.front().name());
        return Json{{"owner", cards.front().name()}};
    }
    // node-add, node-rm
    auto  all   = domain().value_or(Domain{.nodes = {*node}, .secret = oself::hex(made())});
    auto& nodes = all.nodes;
    if (asked == "node-add") {
        const auto cards = cards_in(word(with, "cards"));
        if (cards.empty() || cards.front().keys.subject() != openself::Subject::node) return no("what was given", "is no card of a node", "luban node card, there");
        const auto& name = cards.front().name();
        if (std::ranges::contains(nodes, name)) return Json{{"node", name}, {"nodes", nodes}};
        nodes.push_back(name);
        const auto said = say(all);
        if (!said) return std::unexpected(said.error());
        noted("a node of the owner's is there", name);
        return Json{{"node", name}, {"nodes", nodes}};
    }
    const auto name = word(with, "node");
    const auto one  = std::ranges::find_if(nodes, [&](const std::string& n) { return !name.empty() && n.starts_with(name); });
    if (one == nodes.end()) return no(name.empty() ? std::string{"a node"} : name, "is none of the owner's nodes", "luban node");
    if (*one == *node) return no("this node", "is not taken out here", "at another node of its owner");
    const auto gone = *one;
    nodes.erase(one);
    // What the others know each other by is another from then on: the one that goes has the old one.
    all.secret      = oself::hex(made());
    const auto said = say(all);
    if (!said) return std::unexpected(said.error());
    noted("a node is the owner's no more", gone);
    return Json{{"node", gone}, {"nodes", nodes}};
}

}  // namespace luban

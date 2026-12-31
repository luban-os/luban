// luban.service.nodes.settings: what a person says of this node and the others, in `node.toml` of their home. Without that file it
// has to do with nobody else: what is agreed on here stays here.
//
//   called = "study"                  what others are told it is called; without it nothing
//   listen = "0.0.0.0:7411"           others come in there; without it this node goes to others, and nobody comes
//   at     = ["home.example.org:7411"]    where it is found, as it tells whoever is to know
//   inbox  = ["<name of a node>"]     nodes beside this one that take letters for those here; where neither this nor `at` is said, two
//                                     of those it knows do
//   takes  = "known"                  whose letters it keeps until they are fetched: none, domain, related, known
//   relays = "domain"                 whom it joins to one another: none, domain, related
//   lets   = "none"                   whose people may do here what its owner may, from another node (`luban at`): none, domain
//   own    = false                    its admin alone looks after it, and not that of the node its owner chose for all of theirs
//   try    = ["move"]                 experiments that are tried here; without a word none is. `move`: runs go on at another node
//   link   = true                     it finds the nodes of its owner on the same network
//   introduce = false                 it is told of, and those here, to whoever asks for them by name
//   knows  = 1000                     so many others at most; those that were silent longest are forgotten
//   forgets = 90                      after so many days without a word, of those in which this node was there; never those of its owner, nor
//                                     anybody with whom something is agreed on
export module luban.service.nodes.settings;

import std;
export import openferry;
export import luban.home;
export import luban.home.terms;

export namespace luban {

struct Node_settings {
    bool                     on { false };    // it has to do with others
    std::string              called, listen;
    std::vector<std::string> at, inbox;
    openferry::TakesFor      takes { openferry::TakesFor::known }, relays { openferry::TakesFor::domain };
    bool                     lets { false }, own { false };
    std::vector<std::string> tries;
    bool                     link { true }, introduce { false };
    std::size_t              knows { openferry::contacts };
    std::chrono::days        forgets { std::chrono::duration_cast<std::chrono::days>(openferry::silent) };
    std::string              print;           // of the text: which settings somebody keeps to
};
// What is no more than tried yet, by the names `try` knows.
inline constexpr std::string_view kExperiments[] = {"move"}, kMove = kExperiments[0];
std::expected<Node_settings, Problems> read_node_settings(std::string_view toml);
std::expected<Node_settings, Problems> node_settings(const Home& home);

// The same text with a word said anew, as a person has it on a command line; none: it is taken out. Nothing where the text does not read.
std::optional<std::string> with_setting(std::string_view toml, std::string_view word, const std::vector<std::string>& values);

}  // namespace luban

module :private;

import tomlplusplus;
import luban.home.config;
import luban.oferry.tcp;
import luban.sha.sha256;
import openself;

namespace luban {

namespace {

constexpr std::int64_t kFewest = 10, kMost = 100'000, kLongest = 3650;

}  // namespace

std::expected<Node_settings, Problems> read_node_settings(std::string_view text) {
    Problems      wrong;
    Node_settings out {.on = true};
    toml::table   all;
    try {
        all = toml::parse(text);
    } catch (const toml::parse_error& e) {
        return std::unexpected(Problems{{std::format("node.toml: line {}", e.source().begin.line), std::string{e.description()}, {}}});
    }
    const auto say = [&](const toml::key& key, std::string what, std::string help = {}) { wrong.push_back({std::format("node.toml: {} (line {})", key.str(), key.source().begin.line), std::move(what), std::move(help)}); };
    const auto who = [&](const toml::key& key, const std::optional<std::string>& word, openferry::TakesFor& into) {
        const auto one = std::ranges::find(openferry::takes_for, word.value_or(""));
        if (one == std::end(openferry::takes_for)) return say(key, "is none of these", "none, domain, related, known");
        into = static_cast<openferry::TakesFor>(one - std::begin(openferry::takes_for));
    };
    for (const auto& [key, node] : all) {
        const auto               name  = key.str();
        const auto               word  = node.value_exact<std::string>();
        const auto               number = node.value_exact<std::int64_t>().value_or(0);
        std::vector<std::string> words;
        if (const auto* list = node.as_array())
            for (const auto& one : *list) words.push_back(one.value_exact<std::string>().value_or(""));
        if (name == "called" && word && word->size() <= 64) out.called = *word;
        else if (name == "listen" && word) {
            if (!oferry::place_in(*word)) say(key, "is no address and port", "0.0.0.0:7411");
            out.listen = *word;
        } else if (name == "at" && node.is_array()) {
            for (const auto& one : words)
                if (!oferry::place_in(one)) say(key, std::format("`{}` is no address or name with a port", one), "home.example.org:7411");
            out.at = std::move(words);
        } else if (name == "inbox" && node.is_array()) {
            for (const auto& one : words)
                if (!openself::is_name(one)) say(key, std::format("`{}` is no name of a node", one), "as `luban node` there says it");
            out.inbox = std::move(words);
        } else if (name == "takes") who(key, word, out.takes);
        else if (name == "relays") {
            who(key, word, out.relays);
            if (out.relays == openferry::TakesFor::known) say(key, "costs what it carries, and is not for everybody who is known", "none, domain, related");
        } else if (name == "lets" && (word == "none" || word == "domain")) out.lets = word == "domain";
        else if (name == "own" && node.is_boolean()) out.own = *node.value<bool>();
        else if (name == "try" && node.is_array()) {
            for (const auto& one : words)
                if (!std::ranges::contains(kExperiments, one)) say(key, std::format("has `{}`, which is no experiment", one), kExperiments | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>());
            out.tries = std::move(words);
        } else if (name == "link" && node.is_boolean()) out.link = *node.value<bool>();
        else if (name == "introduce" && node.is_boolean()) out.introduce = *node.value<bool>();
        else if (name == "knows" && number >= kFewest && number <= kMost) out.knows = static_cast<std::size_t>(number);
        else if (name == "forgets" && number >= 1 && number <= kLongest) out.forgets = std::chrono::days{number};
        else if (name == "knows") say(key, "is no number of others that a node knows", std::format("{} to {}", kFewest, kMost));
        else if (name == "forgets") say(key, "is no number of days", std::format("1 to {}", kLongest));
        else say(key, "is not known, or of another kind", "called, listen, at, inbox, takes, relays, lets, own, try, link, introduce, knows, forgets");
    }
    if (!wrong.empty()) return std::unexpected(std::move(wrong));
    out.print = sha256::hex(text).substr(0, 16);
    return out;
}

std::expected<Node_settings, Problems> node_settings(const Home& home) {
    const auto text = read_file(home.node_settings());
    if (!text) return std::unexpected(Problems{{home.node_settings().string(), std::format("cannot be read: {}", text.error()), {}}});
    return *text ? read_node_settings(**text) : Node_settings{};
}

std::optional<std::string> with_setting(std::string_view toml, std::string_view word, const std::vector<std::string>& values) {
    if (values.empty()) return without_word(toml, word);
    if (word == "link" || word == "introduce" || word == "own") return with_word(toml, word, values.front() == "yes" ? "true" : "false");
    // A number as it was typed: what is none is said where it is read, by its name.
    if ((word == "knows" || word == "forgets") && !values.front().empty() && values.front().find_first_not_of("0123456789") == std::string::npos) return with_word(toml, word, values.front());
    return with_word(toml, word, word == "at" || word == "inbox" || word == "try" ? as_toml(std::span{values}) : as_toml(std::string_view{values.front()}));
}

}  // namespace luban

// luban.authority.wording: what a question says, for whoever answers it. Sentences of luban's, each with what somebody chose in its places:
// together they are one text, and a reader of another language is given each sentence in theirs. What somebody chose is put into its place
// there and is never read for words, so that nothing they wrote can pass for something luban says.
export module luban.authority.wording;

import std;
export import luban.home.terms;

export namespace luban {

class Wording {
public:
    struct Sentence {
        std::string              form;      // `{}` for each that was chosen, in their order
        std::vector<std::string> chosen;
        bool operator==(const Sentence&) const = default;
    };
    Wording() = default;
    // What somebody else worded.
    Wording(std::string text) { if (!text.empty()) say("{}", {std::move(text)}); }
    Wording& say(std::string form, std::vector<std::string> chosen = {}) { return sentences_.push_back({std::move(form), std::move(chosen)}), *this; }
    Wording& say(const Wording& more) { return sentences_.append_range(more.sentences_), *this; }

    std::string text() const;
    std::span<const Sentence> sentences() const { return sentences_; }
    // Each that was chosen, as `change` has it.
    void change(const std::function<std::string(std::string_view)>& change);

private:
    std::vector<Sentence> sentences_;
};

// `{}` in the order of `chosen`, and `{1}` for the second of them. One that is not there stays as it is written.
std::string filled(std::string_view form, std::span<const std::string> chosen);

Json to_json(const Wording& wording);
Wording read_wording(const Json& json);    // as far as it reads

}  // namespace luban

module :private;

namespace luban {

std::string filled(std::string_view form, std::span<const std::string> chosen) {
    std::string out;
    std::size_t next = 0;
    while (!form.empty()) {
        const auto open = form.find('{'), close = form.find('}', open == form.npos ? open : open + 1);
        out += form.substr(0, open);
        if (open == form.npos) break;
        if (close == form.npos) return out += form.substr(open);
        const auto place = form.substr(open + 1, close - open - 1);
        const auto which = place.empty() ? next++ : place.size() == 1 && place[0] >= '0' && place[0] <= '9' ? static_cast<std::size_t>(place[0] - '0') : chosen.size();
        out += which < chosen.size() ? std::string_view{chosen[which]} : form.substr(open, close - open + 1);
        form.remove_prefix(close + 1);
    }
    return out;
}

std::string Wording::text() const {
    std::string out;
    for (const auto& one : sentences_) out += filled(one.form, one.chosen);
    return out;
}

void Wording::change(const std::function<std::string(std::string_view)>& change) {
    for (auto& one : sentences_)
        for (auto& chosen : one.chosen) chosen = change(chosen);
}

Json to_json(const Wording& wording) {
    Json out = Json::array();
    for (const auto& [form, chosen] : wording.sentences()) {
        Json one = Json::array({form});
        for (const auto& c : chosen) one.push_back(c);
        out.push_back(std::move(one));
    }
    return out;
}

Wording read_wording(const Json& json) {
    Wording out;
    if (!json.is_array()) return out;
    for (const auto& one : json) {
        if (!one.is_array() || one.empty() || !std::ranges::all_of(one, [](const Json& w) { return w.is_string(); })) return {};
        out.say(one.front().get<std::string>(), one | std::views::drop(1) | std::views::transform([](const Json& w) { return w.get<std::string>(); }) | std::ranges::to<std::vector>());
    }
    return out;
}

}  // namespace luban

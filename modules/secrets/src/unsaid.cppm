// luban.secrets.unsaid: text as it may leave where it was written: into a record, to somebody who is not its owner, into what
// is remembered. A secret in it is a mark (luban.secrets), by this machine's key and with the rules a person added in
// `secrets.toml`. What the rules do not know they cannot hide.
export module luban.secrets.unsaid;

import std;
export import luban.home;
export import luban.home.terms;

export namespace luban {

std::string without_secrets(const Home& home, std::string_view text);
// Of every text in it.
Json        all_without_secrets(const Home& home, Json json);

}  // namespace luban

module :private;

import luban.secrets;

namespace luban {

namespace {

// One home for each program: its key, and the rules as long as the file with the person's own is what it was.
struct Hiding {
    std::mutex                  lock;
    std::string                 key;
    std::optional<std::string>  own;
    std::shared_ptr<const Secret_rules> rules;
};

// What texts are looked through with, as it is now.
struct Now {
    std::string                         key;
    std::shared_ptr<const Secret_rules> rules;

    explicit Now(const Home& home) {
        static Hiding with;
        const std::scoped_lock held{with.lock};
        if (with.key.empty()) {
            // Without the machine's, marks are still marks, and no two of different days are alike.
            std::random_device any;
            with.key = secrets_key(home).value_or(std::format("{:08x}{:08x}{:08x}{:08x}", any(), any(), any(), any()));
        }
        auto own = read_file(home.root / "secrets.toml").value_or(std::nullopt).value_or("");
        if (own != with.own) {
            auto read  = read_secret_rules(own);
            with.rules = std::make_shared<const Secret_rules>(read ? std::move(*read) : secret_rules());
            with.own   = std::move(own);
        }
        rules = with.rules;
        key   = with.key;
    }
    std::string of(std::string_view text) const { return hidden(text, key, *rules).text; }
    void        in(Json& json) const {
        if (json.is_string()) json = of(json.get_ref<const std::string&>());
        else if (json.is_structured())
            for (auto& one : json) in(one);
    }
};

}  // namespace

std::string without_secrets(const Home& home, std::string_view text) { return Now{home}.of(text); }

Json all_without_secrets(const Home& home, Json json) {
    Now{home}.in(json);
    return json;
}

}  // namespace luban

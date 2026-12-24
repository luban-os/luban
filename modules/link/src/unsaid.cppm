// luban.run.unsaid: text as it may leave where it was written: into a record, to somebody who is not its owner, into what
// is remembered. A secret in it is a mark (luban.run.secrets), by this machine's key and with the rules a person added in
// `secrets.toml`. What the rules do not know they cannot hide.
export module luban.run.unsaid;

import std;
export import luban.run.home;
export import luban.run.record;

export namespace luban::run {

std::string without_secrets(const Home& home, std::string_view text);
// Of every text in it.
Json        all_without_secrets(const Home& home, Json json);

}  // namespace luban::run

module :private;

import luban.run.secrets;

namespace luban::run {

namespace {

// One home for each program: its key, and the rules as long as the file with the person's own is what it was.
struct Hiding {
    std::mutex                  lock;
    std::string                 key;
    std::optional<std::string>  own;
    std::shared_ptr<const Secret_rules> rules;
};

}  // namespace

std::string without_secrets(const Home& home, std::string_view text) {
    static Hiding with;
    std::shared_ptr<const Secret_rules> rules;
    std::string                         key;
    {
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
    return hidden(text, key, *rules).text;
}

Json all_without_secrets(const Home& home, Json json) {
    if (json.is_string()) return without_secrets(home, std::string_view{json.get_ref<const std::string&>()});
    if (json.is_structured())
        for (auto& one : json) one = all_without_secrets(home, std::move(one));
    return json;
}

}  // namespace luban::run

// luban.service.runs.keys: the keys of this system's subjects, its owner, its node, its agents. They are made here, kept here and used here, and
// nobody else has them: whoever wants something signed gives its text and has the signature.
//
// On the disk each is sealed with one key of this home, which the system keeps for its person (openkal.secret) where it has
// a place for that; else that is a file beside them, and they are as private as the person's home directory is. The key that comes
// after the current one is not needed until that one is lost: it can be taken out and kept elsewhere, and is brought back then.
export module luban.service.runs.keys;

import std;
export import luban.home;
export import luban.home.terms;
export import luban.oself;

export namespace luban {

class Keys {
public:
    // `own_store`: keep the key of this home in the system's store where there is one. A home that is somebody's by a name of its
    // own ($LUBAN_HOME) is whole by itself, and is taken elsewhere whole.
    Keys(const Home& home, bool own_store);
    ~Keys();
    Keys(const Keys&)            = delete;
    Keys& operator=(const Keys&) = delete;

    // A new subject, whose inception says `more`; and the one there is with its next key, where `holds` says what holds after a
    // split. The key line, as others have it. Asked again with the line as it was before, because whoever asked ended before
    // that was written, the answer is the same.
    std::expected<std::string, Problems> begin(openself::Subject subject, const oself::Json& more = oself::Json::object());
    std::expected<std::string, Problems> next(std::string_view line, std::span<const std::string> holds = {});
    // By the current key of a subject: that and the signature. A text that is no statement of openself is not signed.
    struct Signed {
        std::string key, signature;
    };
    std::expected<Signed, Problems> sign(std::string_view subject, std::string_view text);
    bool                            has(std::string_view subject) const;

    // The next key of a subject as text, which is nowhere here then; and brought back.
    std::expected<std::string, Problems> take_out(std::string_view subject);
    std::expected<void, Problems>        bring(std::string_view line, std::string_view text);

    enum class Kept : std::uint8_t { nowhere, store, file };
    Kept kept() const;    // the key of this home

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace luban

module :private;

import mcpplibs.mwrap.libsodium;
import mcpplibs.os.keyring;
import mcpplibs.os.random;

namespace luban {

namespace fs      = std::filesystem;
namespace keyring = mcpplibs::os::keyring;
namespace sodium  = mcpplibs::mwrap::libsodium::macros;
using oself::Bytes32;

namespace {

constexpr std::string_view kService = "luban", kOne = "home", kInTheStore = "store\n";
constexpr std::string_view kNext = ".next", kAfter = ".after", kLine = ".line";    // beside a current key: the next, the one after it, the line that has it
constexpr std::size_t      kNonce = sodium::crypto_secretbox_NONCEBYTES, kSeal = sodium::crypto_secretbox_MACBYTES;

std::unexpected<Problems> no(std::string where, std::string what, std::string help = {}) { return std::unexpected(Problems{{std::move(where), std::move(what), std::move(help)}}); }

unsigned char*       raw(std::string& text) { return reinterpret_cast<unsigned char*>(text.data()); }
const unsigned char* raw(std::string_view text) { return reinterpret_cast<const unsigned char*>(text.data()); }

Bytes32 made() {
    Bytes32 out {};
    if (!mcpplibs::os::random::fill(std::as_writable_bytes(std::span{out}))) std::abort();    // nothing made without them is safe
    return out;
}

// 32 bytes that are gone from here when they are no longer needed.
struct Seed {
    Bytes32 bytes {};
    Seed() = default;
    explicit Seed(const Bytes32& from) : bytes(from) {}
    Seed(const Seed&)            = default;
    Seed& operator=(const Seed&) = default;
    ~Seed() { sodium_memzero(bytes.data(), bytes.size()); }
};

std::string sealed(const Bytes32& with, const Bytes32& what) {
    std::string out(kNonce + kSeal + what.size(), '\0');
    if (!mcpplibs::os::random::fill(std::as_writable_bytes(std::span{out}.first(kNonce)))) std::abort();
    crypto_secretbox_easy(raw(out) + kNonce, what.data(), what.size(), raw(out), with.data());
    return oself::hex({raw(out), out.size()});
}

std::optional<Seed> opened(const Bytes32& with, std::string_view text) {
    while (text.ends_with('\n')) text.remove_suffix(1);
    Seed        out;
    std::string bytes(kNonce + kSeal + out.bytes.size(), '\0');
    if (text.size() != 2 * bytes.size()) return std::nullopt;
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        unsigned value = 0;
        if (const auto [end, bad] = std::from_chars(text.data() + 2 * i, text.data() + 2 * i + 2, value, 16); bad != std::errc{} || end != text.data() + 2 * i + 2) return std::nullopt;
        bytes[i] = static_cast<char>(value);
    }
    if (crypto_secretbox_open_easy(out.bytes.data(), raw(bytes) + kNonce, bytes.size() - kNonce, raw(bytes), with.data()) != 0) return std::nullopt;
    return out;
}

}  // namespace

struct Keys::Impl {
    fs::path                                  root;
    std::string                               account;
    bool                                      own_store { false };
    mutable std::mutex                        lock;
    std::optional<Seed>                       home;
    Kept                                      kept { Kept::nowhere };
    std::map<std::string, Seed, std::less<>> known;    // current ones that were used

    fs::path file(std::string_view name, std::string_view end = {}) const { return root / std::format("{}{}", name, end); }

    std::expected<void, Problems> write(const fs::path& to, std::string_view text) const {
        std::error_code ec;
        fs::create_directories(root, ec);
        if (ec) return no(root.string(), std::format("cannot be made: {}", ec.message()));
        if (const auto done = write_file(to, text, true); !done) return no(to.string(), std::format("cannot be written: {}", done.error()));
        return {};
    }

    // The key all the others are sealed with. That it is in the system's store is written down, so that one that cannot be
    // had for now is not taken for one that was never made.
    std::expected<const Bytes32*, Problems> of_this_home(bool make) {
        if (home) return &home->bytes;
        const auto at   = file(kOne);
        const auto text = read_file(at);
        if (!text) return no(at.string(), std::format("cannot be read: {}", text.error()));
        if (*text && **text != kInTheStore) {
            std::string_view hex = **text;
            while (hex.ends_with('\n')) hex.remove_suffix(1);
            const auto is = oself::bytes32(hex);
            if (!is) return no(at.string(), "does not read", "what was signed until now stays good; the subjects here need new names");
            kept = Kept::file;
            return &home.emplace(*is).bytes;
        }
        const keyring::key name {kService, account};
        if (*text) {
            const auto is = keyring::get(name);
            const auto of = is ? oself::bytes32(is->view()) : std::nullopt;
            if (!of) return no("the keys of this home", std::format("cannot be had now: {}", is ? "what the system keeps is none of them" : is.error().message()), "log in to the desktop, or unlock its store of passwords");
            kept = Kept::store;
            return &home.emplace(*of).bytes;
        }
        if (!make) return no("the keys of this home", "were never made");
        const auto anew = made();
        if (own_store && keyring::put(name, oself::hex(anew))) {
            // Kept only where it comes back as it was.
            const auto is = keyring::get(name);
            if (is && is->view() == oself::hex(anew)) {
                if (auto done = write(at, kInTheStore); !done) return std::unexpected(done.error());
                kept = Kept::store;
                return &home.emplace(anew).bytes;
            }
        }
        if (auto done = write(at, oself::hex(anew) + "\n"); !done) return std::unexpected(done.error());
        kept = Kept::file;
        return &home.emplace(anew).bytes;
    }

    std::expected<Seed, Problems> read(std::string_view name, std::string_view end) {
        if (!openself::is_digest(name)) return no(std::string{name}, "is no name of a subject");
        const auto with = of_this_home(false);
        if (!with) return std::unexpected(with.error());
        const auto at   = file(name, end);
        const auto text = read_file(at);
        if (!text) return no(at.string(), std::format("cannot be read: {}", text.error()));
        if (!*text) return no(std::format("{}{}", name.substr(0, 12), end.empty() ? "" : "'s next key"), "is not here");
        const auto is = opened(**with, **text);
        if (!is) return no(at.string(), "was sealed with another key than this home has");
        return *is;
    }

    // The next key is the current one, and the one after it the next. Nothing where that was done.
    std::expected<void, Problems> move(const std::string& name) {
        std::error_code ec;
        if (!fs::exists(file(name, kAfter), ec)) return {};
        const auto promised = read(name, kNext);
        if (!promised) return std::unexpected(promised.error());
        if (auto done = keep(name, {}, *promised); !done) return std::unexpected(done.error());
        fs::rename(file(name, kAfter), file(name, kNext), ec);
        if (ec) return no(name.substr(0, 12), std::format("has its new key, and the one after it is not in its place: {}", ec.message()));
        known.insert_or_assign(name, *promised);
        return {};
    }
    // The line that was signed last, where that is `line` and one more.
    std::optional<std::expected<std::string, Problems>> took_up(const oself::KeyLine& line) {
        const auto text = read_file(file(line.name(), kLine));
        if (!text || !*text) return std::nullopt;
        const auto made = oself::KeyLine::read(**text);
        if (!made || !line.begins(*made) || made->statements().size() != line.statements().size() + 1) return std::nullopt;
        if (auto done = move(line.name()); !done) return std::unexpected(done.error());
        return made->text();
    }

    std::expected<void, Problems> keep(std::string_view name, std::string_view end, const Seed& what) {
        const auto with = of_this_home(true);
        if (!with) return std::unexpected(with.error());
        return write(file(name, end), sealed(**with, what.bytes) + "\n");
    }
};

Keys::Keys(const Home& home, bool own_store) : impl_(std::make_unique<Impl>()) {
    oself::ready();
    impl_->root      = home.keys();
    impl_->account   = std::format("keys of {}", plain(home.root.string()));
    impl_->own_store = own_store;
}
Keys::~Keys() = default;

std::expected<std::string, Problems> Keys::begin(openself::Subject subject, const oself::Json& more) {
    const std::scoped_lock held{impl_->lock};
    const Seed first {made()}, next {made()};
    const auto line = oself::begin(subject, oself::signer(first.bytes), oself::hex(oself::public_of(next.bytes)), now(), more);
    if (!line) return no("a new subject", "cannot be signed");
    // The next one first: a subject whose current key is here has one after it.
    if (auto kept = impl_->keep(line->name(), kNext, next); !kept) return std::unexpected(kept.error());
    if (auto kept = impl_->keep(line->name(), {}, first); !kept) return std::unexpected(kept.error());
    impl_->known.insert_or_assign(line->name(), first);
    return line->text();
}

std::expected<std::string, Problems> Keys::next(std::string_view text, std::span<const std::string> holds) {
    const auto line = oself::KeyLine::read(text);
    if (!line) return no("the keys", "do not read");
    const std::scoped_lock held{impl_->lock};
    // Ended at any point of what follows, it is taken up here by the line that was signed.
    if (const auto made = impl_->took_up(*line)) return *made;
    const auto promised = impl_->read(line->name(), kNext);
    if (!promised) return std::unexpected(Problems{{promised.error().front().where, promised.error().front().what, "bring it back first, where it was taken out: luban agent keys <name> --bring <file>"}});
    const Seed after {made()};
    const auto out = oself::rotate(*line, oself::signer(promised->bytes), oself::hex(oself::public_of(after.bytes)), now(), holds);
    if (!out) return no(line->name().substr(0, 12), "has another next key than the one that is here");
    if (auto kept = impl_->keep(line->name(), kAfter, after); !kept) return std::unexpected(kept.error());
    if (auto kept = impl_->write(impl_->file(line->name(), kLine), out->text()); !kept) return std::unexpected(kept.error());
    if (auto done = impl_->move(line->name()); !done) return std::unexpected(done.error());
    return out->text();
}

std::expected<Keys::Signed, Problems> Keys::sign(std::string_view subject, std::string_view text) {
    if (!text.starts_with(openself::signed_as)) return no("what is to be signed", "is no statement");
    const std::scoped_lock held{impl_->lock};
    auto it = impl_->known.find(subject);
    if (it == impl_->known.end()) {
        auto is = impl_->read(subject, {});
        if (!is) return std::unexpected(is.error());
        it = impl_->known.emplace(std::string{subject}, *is).first;
    }
    const auto by = oself::signer(it->second.bytes);
    return Signed{by.key, by.sign(text)};
}

bool Keys::has(std::string_view subject) const {
    std::error_code none;
    return openself::is_digest(subject) && fs::exists(impl_->file(subject), none);
}

std::expected<std::string, Problems> Keys::take_out(std::string_view subject) {
    const std::scoped_lock held{impl_->lock};
    const auto is = impl_->read(subject, kNext);
    if (!is) return std::unexpected(is.error());
    std::error_code ec;
    if (!fs::remove(impl_->file(subject, kNext), ec)) return no(std::string{subject.substr(0, 12)}, std::format("has its next key still, which cannot be removed: {}", ec.message()));
    return oself::hex(is->bytes);
}

std::expected<void, Problems> Keys::bring(std::string_view text, std::string_view key) {
    const auto line = oself::KeyLine::read(text);
    if (!line) return no("the keys", "do not read");
    while (key.ends_with('\n') || key.ends_with('\r')) key.remove_suffix(1);
    const auto is = oself::bytes32(key);
    // It is the one that was promised, or it is of no use.
    const Seed seed {is.value_or(Bytes32{})};
    const auto pub      = oself::public_of(seed.bytes);
    const auto promised = oself::text_in(line->statements().back().body, "next");
    if (!is || promised != oself::sha256({reinterpret_cast<const char*>(pub.data()), pub.size()})) return no("what was brought", std::format("is not the next key of {}", line->name().substr(0, 12)));
    const std::scoped_lock held{impl_->lock};
    return impl_->keep(line->name(), kNext, seed);
}

Keys::Kept Keys::kept() const {
    const std::scoped_lock held{impl_->lock};
    static_cast<void>(impl_->of_this_home(false));
    return impl_->kept;
}

}  // namespace luban

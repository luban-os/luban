// The keys of this system's subjects: what is on the disk tells nobody one, what is signed is good for others, and whatever
// ends in the middle leaves a subject that goes on.
import std;
import luban.service.runs.keys;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban;

namespace {

namespace fs = std::filesystem;

struct Place {
    Home home {fs::temp_directory_path() / std::format("luban-keys-{:08x}{:08x}", std::random_device{}(), std::random_device{}())};
    Place() = default;
    Place(const Place&) = delete;
    ~Place() { std::error_code ec; fs::remove_all(home.root, ec); }
    Keys keys() const { return Keys{home, false}; }
    fs::path file(std::string_view name, std::string_view end = {}) const { return home.keys() / std::format("{}{}", name, end); }
    std::string text(std::string_view name, std::string_view end = {}) const { return read_file(file(name, end)).value().value_or(""); }
};
std::string statement(std::string_view what) { return std::format("{}{{\"what\":\"{}\"}}", openself::signed_as, what); }
oself::KeyLine line_of(std::string_view text) { return oself::KeyLine::read(text).value(); }
template<class T>
std::string why(const std::expected<T, Problems>& said) {
    if (said) return {};
    const auto& first = said.error().front();
    return std::format("{}: {} ({})", first.where, first.what, first.help);
}

}  // namespace

UTest Keys__ASubjectSignsWhatOthersFindGood{"Keys.ASubjectSignsWhatOthersFindGood", clause{"RUN-KEYS"}, [] {
    const Place place;
    auto        keys = place.keys();
    const auto  text = keys.begin(openself::Subject::agent);
    expect(fatal(text.has_value())) << why(text);
    const auto line = line_of(*text);
    expect(line.subject() == openself::Subject::agent && keys.has(line.name()) && eq(keys.kept(), Keys::Kept::file));
    const auto by = keys.sign(line.name(), statement("one"));
    expect(fatal(by.has_value())) << why(by);
    expect(eq(by->key, line.key()) && oself::verify(by->key, statement("one"), by->signature) && !oself::verify(by->key, statement("two"), by->signature));
    // By whoever has the home next, as well.
    const auto again = place.keys().sign(line.name(), statement("one"));
    expect(again.has_value() && eq(again->signature, by->signature)) << why(again);
}};

UTest Keys__NothingButAStatementIsSigned{"Keys.NothingButAStatementIsSigned", clause{"RUN-KEYS"}, [] {
    const Place place;
    auto        keys = place.keys();
    const auto  line = line_of(keys.begin(openself::Subject::person).value());
    expect(why(keys.sign(line.name(), "a letter to somebody")).contains("is no statement"));
    expect(why(keys.sign(std::string(64, 'a'), statement("one"))).contains("is not here"));
    expect(why(keys.sign("../../runs/1/run.json", statement("one"))).contains("no name of a subject"));
}};

UTest Keys__WhatIsOnTheDiskTellsNobodyAKey{"Keys.WhatIsOnTheDiskTellsNobodyAKey", clause{"RUN-KEYS"}, [] {
    const Place place;
    auto        keys = place.keys();
    const auto  line = line_of(keys.begin(openself::Subject::agent).value());
    const auto  next = keys.take_out(line.name()).value();
    expect(!fs::exists(place.file(line.name(), ".next")));
    fs::remove(place.file("home"));
    expect(why(place.keys().sign(line.name(), statement("one"))).contains("never made"));
    // Another home's key opens none of them, and one that was changed is not taken for it.
    write_file(place.file("home"), std::string(64, '7') + "\n").value();
    expect(why(place.keys().sign(line.name(), statement("one"))).contains("sealed with another key"));
    expect(!place.text(line.name()).contains(next));
}};

UTest Keys__TheNextKeyTakesThePlaceOfTheCurrentOne{"Keys.TheNextKeyTakesThePlaceOfTheCurrentOne", clause{"RUN-KEYS"}, [] {
    const Place place;
    auto        keys  = place.keys();
    const auto  first = keys.begin(openself::Subject::agent).value();
    const auto  second = keys.next(first);
    expect(fatal(second.has_value())) << why(second);
    const auto was = line_of(first), is = line_of(*second);
    expect(eq(was.name(), is.name()) && ne(was.key(), is.key()) && was.begins(is) && eq(is.keys().size(), 2u));
    expect(eq(keys.sign(is.name(), statement("one")).value().key, is.key()) && eq(place.keys().sign(is.name(), statement("one")).value().key, is.key()));
    const auto third = keys.next(*second);
    expect(third.has_value() && eq(line_of(*third).keys().size(), 3u)) << why(third);
    // Another line of the same name than the one its keys are of is refused.
    expect(why(keys.next(first)).contains("another next key"));
}};

// Whoever asks for the next key may end before the line is written, and so may the one that makes it, at each of its steps.
UTest Keys__ANextKeyThatWasCutShortIsTakenUp{"Keys.ANextKeyThatWasCutShortIsTakenUp", clause{"RUN-KEYS"}, [] {
    const Place place;
    const auto  first = place.keys().begin(openself::Subject::agent).value();
    const auto  name  = line_of(first).name();
    const auto  was = place.text(name), next = place.text(name, ".next");
    const auto  second = place.keys().next(first).value();
    const auto  key    = line_of(second).key();
    expect(eq(place.keys().next(first).value(), second)) << "asked again it is the same";
    const auto after = place.text(name, ".next");
    // As it is before the current one is written, and before the one after it is in its place.
    for (const bool moved : {false, true}) {
        write_file(place.file(name), moved ? place.text(name) : was).value();
        write_file(place.file(name, ".next"), next).value();
        write_file(place.file(name, ".after"), after).value();
        auto       keys  = place.keys();
        const auto again = keys.next(first);
        expect(again.has_value() && eq(*again, second)) << why(again);
        expect(eq(keys.sign(name, statement("one")).value().key, key) && eq(place.text(name, ".next"), after) && !fs::exists(place.file(name, ".after")));
    }
    // And before the line was: nothing was said to anybody, so it is another one, which is good.
    fs::remove(place.file(name, ".line"));
    write_file(place.file(name), was).value();
    write_file(place.file(name, ".next"), next).value();
    write_file(place.file(name, ".after"), after).value();
    const auto other = place.keys().next(first);
    expect(other.has_value() && eq(line_of(*other).key(), key)) << why(other);
    expect(place.keys().next(*other).has_value());
}};

UTest Keys__TheNextKeyIsKeptElsewhereAndBroughtBack{"Keys.TheNextKeyIsKeptElsewhereAndBroughtBack", clause{"RUN-KEYS"}, [] {
    const Place place;
    auto        keys  = place.keys();
    const auto  first = keys.begin(openself::Subject::person).value();
    const auto  name  = line_of(first).name();
    const auto  out   = keys.take_out(name);
    expect(fatal(out.has_value())) << why(out);
    expect(why(keys.take_out(name)).contains("is not here"));
    const auto no = keys.next(first);
    expect(why(no).contains("bring it back first")) << why(no);
    expect(keys.sign(name, statement("one")).has_value()) << "the current one is here still";
    expect(why(keys.bring(first, std::string(64, '3'))).contains("is not the next key"));
    expect(why(keys.bring(first, "no key at all")).contains("is not the next key"));
    expect(keys.bring(first, *out + "\r\n").has_value());
    expect(keys.next(first).has_value());
}};

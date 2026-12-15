// Luban's words through base's i18n mechanism (design 2026-10-19 §7): the domain registers its
// words; English is whole; no key without English; a language without a word falls back per key.
import luban.testkit;
import std;
import luban.i18n;
import luban.service;

import mcpplibs.mtest;

using namespace mcpplibs::mtest;
namespace cap = luban::testkit::cap;
UTest LubanWords__EachDomainsWordsAreWholeInEnglish{"LubanWords.EachDomainsWordsAreWholeInEnglish", tag{"area:core"}, clause{"I18N-DOMAINS"}, [] {
    using luban::i18n::Entry;
    luban::service::register_words();
    luban::i18n::set_language("en");
    // luban's: every word there, and the domain checks clean.
    for (const auto& e : luban::service::words_en()) {
        expect(!static_cast<bool>(e.text.empty())) << e.key;
        expect(eq(luban::i18n::tr(e.key), e.text)) << e.key;
    }
    const auto problems = luban::i18n::check("luban");
    expect(static_cast<bool>(problems.empty())) << problems.front();
    expect(eq(luban::i18n::trf("luban.notes.relayout", 12), "keeps what it was before its move into its own userland (12 MB)"));
    // A language without the word: English, per key; a key nobody wrote: itself.
    static constexpr Entry zh[] = {{"luban.status.versions", "版本"}};
    luban::i18n::register_catalogue("luban", "zh", zh);
    luban::i18n::set_language("zh");
    expect(eq(luban::i18n::tr("luban.status.versions"), "版本"));
    expect(eq(luban::i18n::tr("luban.status.network"), "network"));
    expect(eq(luban::i18n::tr("luban.nobody.wrote.this"), "luban.nobody.wrote.this"));
    // Data's words (a recipe's title) along the same chain.
    expect(eq(luban::i18n::pick({{"en", "Compositor"}, {"zh", "合成器"}}), "合成器"));
    luban::i18n::set_language("en");
}};

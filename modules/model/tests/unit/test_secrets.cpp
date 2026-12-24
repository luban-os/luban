// A secret in a text is told by how it begins, by its name or by looking random, and a mark stands in its place; what
// is ordinary in code and in the files tools write stays as it is.
import std;
import luban.run.home;
import luban.run.secrets;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban::run;
namespace fs = std::filesystem;

namespace {

const std::string kKey = "0123456789abcdef0123456789abcdef";

// The keys of these cases are written in two halves: none of them stands whole in this file.
std::string two(std::string_view a, std::string_view b) { return std::string{a} + std::string{b}; }
const std::string kGithub = two("gh", "p_16C7e42F292c6912E7710c838347Ae178B4a");
const std::string kOpenai = two("sk", "-proj-4fJ9aQ2mZ7xK1pR8tL3vB6nC0dH5gS9wY2eU7iO4");
const std::string kRandom = two("Zq8Rk2Lm9Tx4Wb7N", "c1Pv6Hj3Ds5Fg0Ay8Ue2");

std::string shown(std::string_view text) { return hidden(text, kKey).text; }
// What was taken out of a text, without the marks.
std::vector<std::string> taken(std::string_view text) {
    std::vector<std::string> out;
    for (const auto& s : hidden(text, kKey).found) out.push_back(s.value);
    return out;
}
using Words = std::vector<std::string>;
}  // namespace

UTest Secrets__AKeyIsKnownByHowItBegins{"Secrets.AKeyIsKnownByHowItBegins", tag{"run"}, clause{"RUN-SECRETS"}, [] {
    const auto found = hidden("use " + kGithub + " and " + kOpenai + ".", kKey);
    expect(fatal(eq(found.found.size(), std::size_t{2})));
    expect(found.found[0].mark.starts_with("<secret:github:") && found.found[1].mark.starts_with("<secret:openai:"));
    expect(eq(found.text, std::format("use {} and {}.", found.found[0].mark, found.found[1].mark)));
    for (const auto& one : {two("AK", "IAIOSFODNN7EXAMPLE"), two("xox", "b-123456789012-abcdefghij"), two("glp", "at-Ab3dEf6hIj9kLm2nOp5q"),
                            two("eyJhbGciOiJIUzI1NiJ9", ".eyJzdWIiOiIxMjM0In0.dBjftJeZ4CVPmB92K27uhbUJU1p1r_wW1g")})
        expect(eq(taken("{\"a\":\"x\\n" + one + "\"}"), Words{one})) << one;
    expect(eq(taken("Authorization: Bearer " + kRandom), Words{kRandom}));
    for (const auto text : {".sk-spinner-double-bounce-delay { }", "task-runner-for-the-whole-build-2", "set ghp_ in your environment", "AKIA is how an AWS key id begins"})
        expect(eq(taken(text), Words{})) << text;
}};

// An AWS key id is a word of 20 capitals and digits; `Basic` stands before a secret in an authorization header alone.
UTest Secrets__AWordThatOnlyBeginsLikeAKeyStays{"Secrets.AWordThatOnlyBeginsLikeAKeyStays", tag{"run"}, clause{"RUN-SECRETS"}, [] {
    const auto id = two("AK", "IAIOSFODNN7EXAMPLE"), basic = two("dXNlcjpw", "YXNzd29yZA==");
    for (const auto& text : {id, "the id " + id + " is old.", "(" + id + ")", "AWS_ACCESS_KEY_ID=" + id + "\n"}) expect(eq(taken(text), Words{id})) << text;
    for (const auto& text : {"Authorization: Basic " + basic, "curl -H 'authorization: Basic " + basic + "' x", "{\"Proxy-Authorization\": \"Basic " + basic + "\"}"})
        expect(eq(taken(text), Words{basic})) << text;
    for (const auto& text : {std::string{"# Basic OrderProcessingPipeline"}, std::string{"ASIAN_RESTAURANT_CATEGORIES"}, std::string{"ASIA_SOUTHEAST_REGION"},
                             std::string{"Authorization: Basic authentication_is_Required_here"}, two("ASIA", "NRESTAURANTCATEGORIES"), id + "_REGION", "OLD_" + id, id + "a"})
        expect(eq(taken(text), Words{})) << text;
}};

UTest Secrets__APrivateKeyIsHiddenBetweenItsLines{"Secrets.APrivateKeyIsHiddenBetweenItsLines", tag{"run"}, clause{"RUN-SECRETS"}, [] {
    const std::string body = "MIIEvQIBADANBgkqhkiG9w0BAQEFAASCBKcwggSjAgEAAoIBAQC7\nVJTUt9Us8cKjMzEfYyjiWA4R4ZjkGZ0m2Z3Qe5Nq0m3D2hQ1Vn7\nabc=";
    const std::string key  = two("-----BEGIN RSA PRIVATE", " KEY-----\n") + body + two("\n-----END RSA PRIVATE", " KEY-----\n");
    const auto        out  = hidden(key, kKey);
    expect(fatal(eq(out.found.size(), std::size_t{1})));
    expect(eq(out.found[0].value, body) && out.found[0].mark.starts_with("<secret:private-key:"));
    expect(eq(out.text, two("-----BEGIN RSA PRIVATE", " KEY-----\n") + out.found[0].mark + two("\n-----END RSA PRIVATE", " KEY-----\n")));
    // Written into a string, with its line breaks as two characters.
    const std::string in_json = two("{\"private_key\": \"-----BEGIN PRIVATE", " KEY-----\\nMIIEvQIBADAN\\n-----END PRIVATE KEY-----\\n\"}");
    expect(!shown(in_json).contains("MIIEvQ") && shown(in_json).contains("-----BEGIN") && eq(shown_again(shown(in_json), hidden(in_json, kKey).found), in_json));
    // One that does not end is hidden to the end.
    expect(!shown(two("-----BEGIN PRIVATE", " KEY-----\nMIIEvQIBADAN\n")).contains("MIIEvQ"));
    const std::string certificate = "-----BEGIN CERTIFICATE-----\nMIIDdzCCAl+gAwIBAgIEAgAAuTANBgkqhkiG9w0BAQUFADBaMQswCQYDVQQGEwJJRTES\n"
                                    "MBAGA1UEChMJQmFsdGltb3JlMRMwEQYDVQQLEwpDeWJlclRydXN0MSIwIAYDVQQDExlCYWx0\n-----END CERTIFICATE-----\n";
    expect(eq(shown(certificate), certificate)) << "what is public";
}};

UTest Secrets__AValueUnderATellingName{"Secrets.AValueUnderATellingName", tag{"run"}, clause{"RUN-SECRETS"}, [] {
    expect(eq(taken("PASSWORD=hunter2\nexport API_TOKEN=abcdef\nDB_PASS=s3cr3t!\nAPP_KEY=base64:aGVsbG8=\nHOST=example.org\n"),
              Words{"hunter2", "abcdef", "s3cr3t!", "base64:aGVsbG8="}));
    expect(eq(taken("{ \"client_secret\": \"Zk3-9fQ\", \"apiKey\": \"q1w2e3r4\" }"), Words{"Zk3-9fQ", "q1w2e3r4"}));
    expect(eq(taken("database:\n  password: s3cr3tpw\n"), Words{"s3cr3tpw"}));
    expect(eq(taken("//registry.npmjs.org/:_authToken=abc123def456\n"), Words{"abc123def456"}));
    expect(eq(taken("machine example.org login me password s3cret\n"), Words{"s3cret"}));
    expect(eq(taken("url = postgres://me:p4ss-word@db.example.org:5432/x"), Words{"p4ss-word"}));
    expect(eq(shown("TOKEN=abc123def # ours\n").substr(shown("TOKEN=abc123def # ours\n").find('#')), "# ours\n"));
    // A line of a file and a sentence alike.
    for (const auto& [text, value] : {std::pair{"password=hunter2", "hunter2"}, std::pair{"the login takes password=hunter2 for now", "hunter2"},
                                      std::pair{"DB_PASSWORD=\"correct horse battery\"", "correct horse battery"},
                                      std::pair{"run it with DB_PASSWORD=\"correct horse battery\" set", "correct horse battery"},
                                      std::pair{"api_key: 9f8a7b6c5d4e3f2a1b0c", "9f8a7b6c5d4e3f2a1b0c"}, std::pair{"then api_key: 9f8a7b6c5d4e3f2a1b0c, as told", "9f8a7b6c5d4e3f2a1b0c"},
                                      std::pair{"MY_TOKEN=abc123def456", "abc123def456"}, std::pair{"set MY_TOKEN=abc123def456 first", "abc123def456"},
                                      std::pair{"ENCRYPTION_KEY=9f8a7b6c5d4e3f2a1b0c", "9f8a7b6c5d4e3f2a1b0c"}, std::pair{"password = hunter2", "hunter2"}})
        expect(eq(taken(text), Words{value})) << text;
}};

// Without quotes a value ends with its word. A password or a secret on a line of its own may be words: it ends with the line.
UTest Secrets__AValueWithoutQuotesEndsWithItsWordOrItsLine{"Secrets.AValueWithoutQuotesEndsWithItsWordOrItsLine", tag{"run"}, clause{"RUN-SECRETS"}, [] {
    const std::string lesson = "SORT_KEY=created_at is the only column with an index";
    expect(eq(shown(lesson), lesson));
    for (const auto& [before, value, after] : {std::tuple{"API_TOKEN=", "abc123def456", " was rotated on Monday"}, std::tuple{"DEPLOY_KEY=", "9f8a7b6c5d4e", " is in the vault"},
                                               std::tuple{"export API_KEY=", "q1w2e3r4t5", " ./serve --port 80"}, std::tuple{"- PASSWORD=", "s3cr3tpw", " is the old one"}}) {
        const auto text = std::format("{}{}{}", before, value, after);
        const auto out  = hidden(text, kKey);
        expect(fatal(eq(out.found.size(), std::size_t{1}))) << text;
        expect(eq(out.found[0].value, std::string{value}) && eq(out.text, std::format("{}{}{}", before, out.found[0].mark, after))) << out.text;
    }
    for (const auto& [text, value] : {std::pair{"PASSWORD=correct horse battery", "correct horse battery"}, std::pair{"DB_PASS=correct horse battery\r\nA=1\n", "correct horse battery"},
                                      std::pair{"SECRET=keyboard cat # ours", "keyboard cat"}, std::pair{"PASSWORD=correct, horse battery", "correct, horse battery"},
                                      std::pair{"API_TOKEN=Bearer abc123def456", "abc123def456"}, std::pair{"AUTH_TOKEN=Token abc123def456\n", "abc123def456"}})
        expect(eq(taken(text), Words{value})) << text;
}};

// In a file a person named for its secrets nothing is ordinary under a telling name, however plain its words are.
UTest Secrets__AFileThatWasNamedIsReadMoreStrictly{"Secrets.AFileThatWasNamedIsReadMoreStrictly", tag{"run"}, clause{"RUN-SECRETS"}, [] {
    const auto of = [](std::string_view text, bool named) {
        return hidden(text, kKey, secret_rules(), named).found | std::views::transform(&Secret::value) | std::ranges::to<Words>();
    };
    for (const auto& [text, value] : {std::pair{"database:\n  password: letmein\n  host: db\n", "letmein"}, std::pair{"password: \"correct horse battery\"\n", "correct horse battery"},
                                      std::pair{"{\"password\": \"letmein\", \"port\": 5432}", "letmein"}, std::pair{"spring.datasource.password = letmein\n", "letmein"},
                                      std::pair{"  db_pass: letmein   # ours\n", "letmein"}}) {
        expect(eq(of(text, true), Words{value})) << text;
        expect(eq(of(text, false), Words{})) << "and elsewhere it stays: " << text;
    }
    for (const auto text : {"password = getenv(\"DB_PASSWORD\")", "password: ${DB_PASSWORD}", "password: \"\"", "const token = lexer.next();", "host: example.org\nport: 5432\n"})
        expect(eq(of(text, true), Words{})) << text;
}};

// Found once in such a file it is hidden wherever else it stands there: a word or a number where it is a word of its own.
UTest Secrets__OneIsHiddenWhereverItStandsInItsFile{"Secrets.OneIsHiddenWhereverItStandsInItsFile", tag{"run"}, clause{"RUN-SECRETS"}, [] {
    const std::string value = "hunter2horse9";
    const std::string file  = std::format("DB_PASSWORD={0}\nDSN=Server=db;Uid=app;Pwd={0};\n# was: {0}\nPGPASS=db:5432:app:app:{0}\npwd: {0}\nx{0}y\n", value);
    const auto named = hidden(file, kKey, secret_rules(), true);
    expect(fatal(eq(named.found.size(), std::size_t{1}))) << named.text;
    expect(!named.text.contains(value) && named.text.contains("x" + named.found[0].mark + "y")) << named.text;
    expect(eq(shown_again(named.text, named.found), file) && eq(shown_again(named.text, what_was_hidden(named.text, file, kKey)), file));
    expect(shown(file).contains("# was: " + value)) << "a file nobody named is told by its rules alone";
    const std::string plain = "DB_PASSWORD=swordfish\n# was swordfish\nswordfishes=1\nDB2_PASSWORD=90210777\nPGPASS=db:5432:app:app:90210777\nid=190210777\n"
                              "API_PASSWORD=Pa55w\nAUTH=app:Pa55w\n";
    const auto words = hidden(plain, kKey, secret_rules(), true);
    const auto mark  = [&](std::string_view of) {
        const auto it = std::ranges::find(words.found, of, &Secret::value);
        return it == words.found.end() ? std::string{"(not hidden)"} : it->mark;
    };
    expect(eq(words.text, std::format("DB_PASSWORD={0}\n# was {0}\nswordfishes=1\nDB2_PASSWORD={1}\nPGPASS=db:5432:app:app:{1}\nid=190210777\n"
                                      "API_PASSWORD={2}\nAUTH=app:{2}\n", mark("swordfish"), mark("90210777"), mark("Pa55w"))));
    expect(eq(shown_again(words.text, what_was_hidden(words.text, plain, kKey)), plain));
}};

// However many there are and however alike they begin: tokens of one maker have the same first half.
UTest Secrets__ManyThatBeginAlikeAreFoundInOneReading{"Secrets.ManyThatBeginAlikeAreFoundInOneReading", tag{"run"}, clause{"RUN-SECRETS"}, [] {
    std::string file;
    for (int i = 0; i < 12000; ++i) file += std::format("A{0}_PASSWORD=eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9-{0:08}\n", i);
    const auto begun = std::chrono::steady_clock::now();
    const auto out   = hidden(file, kKey, secret_rules(), true);
    expect(eq(out.found.size(), 12000uz) && !out.text.contains("eyJ"));
    expect(eq(shown_again(out.text, what_was_hidden(out.text, file, kKey)), file));
    expect(eq(hidden(file, kKey, secret_rules(), true, out.found).text, out.text));
    // Each of them looked for at each place where one begins took minutes here.
    expect(std::chrono::steady_clock::now() - begun < std::chrono::seconds{30});
    // One that begins another, and one within another, are found where they stand.
    const std::set<std::string_view> texts {"token", "tokens", "tokens-of", "kens", "other"};
    expect(those_in("a tokens-off", texts) == std::set<std::string_view>{"token", "tokens", "tokens-of", "kens"} && those_in("toke nope", texts).empty());
}};

// What is known to be hidden is hidden by its value, whatever stands around it and whatever the rules say.
UTest Secrets__WhatIsKnownIsHiddenByItsValue{"Secrets.WhatIsKnownIsHiddenByItsValue", tag{"run"}, clause{"RUN-SECRETS"}, [] {
    const auto known = hidden("PASSWORD=hunter2horse9\nTOKEN=" + kRandom + "\n", kKey, secret_rules(), true).found;
    expect(fatal(eq(known.size(), std::size_t{2})));
    for (const auto& text : {std::string{"note hunter2horse9"}, "ahunter2horse9b\n" + kRandom + kRandom, std::string{"zero \0 and hunter2horse9", 24}, std::string{"PASSWORD=hunter2horse9hunter2horse9"}}) {
        const auto out = hidden(text, kKey, secret_rules(), true, known);
        expect(!out.text.contains("hunter2horse9") && !out.text.contains(kRandom)) << out.text;
        expect(eq(shown_again(out.text, what_was_hidden(out.text, text, kKey)), text)) << out.text;
    }
    expect(hidden("note hunter2horse9", kKey, secret_rules(), true).found.empty()) << "which the rules alone would not see";
    expect(eq(hidden("note hunter2horse9", kKey, secret_rules(), true, known).found[0].mark, known[0].mark)) << "by the mark it had";
    const auto all = all_hidden("PASSWORD=hunter2horse9\n", kKey);
    expect(eq(shown_again(all.text, what_was_hidden(all.text, "PASSWORD=hunter2horse9\n", kKey)), std::string{"PASSWORD=hunter2horse9\n"}) && all.text.starts_with("<secret:file:")) << all.text;
}};

// Whatever stands beside a secret, another, a mark, or half of one: its mark stands for it and for nothing else.
UTest Secrets__EveryMarkComesBack{"Secrets.EveryMarkComesBack", tag{"run"}, clause{"RUN-SECRETS"}, [] {
    const auto        rules = read_secret_rules("form = [{ kind = \"acme-internal-deployment-service\", begins = \"acme_\", least = 12 }]\n");
    expect(fatal(rules.has_value()));
    const std::string own = "acme_Ab3dEf6hIj9k", mark = "<secret:key:5bdc>";
    const std::vector<std::string> pieces {kGithub, kOpenai, kRandom, own, mark, "<secret:", "<secret:key:", ">", "=", ":", "://", "@", " ", "\n", "\"", "'", "`", "PASSWORD=", "password: ", "token=\"", "client_secret=",
                                           "Bearer ", "Authorization: Basic ", "-----BEGIN PRIVATE KEY-----\n", "\n-----END PRIVATE KEY-----\n", "hunter2horse9", "a", "#", ";", "\\n", std::string(1, '\0'), "\xc3\xa9"};
    std::mt19937 random {20261224};
    for (int round = 0; round < 6000; ++round) {
        std::string text;
        for (auto n = 1 + random() % 12; n > 0; --n) text += pieces[random() % pieces.size()];
        const auto out  = hidden(text, kKey, *rules, round % 2 == 0);
        const auto back = shown_again(out.text, what_was_hidden(out.text, text, kKey));
        expect(fatal(eq(back, text))) << round << ": " << out.text;
        const auto again = hidden(text, kKey, *rules, true, out.found);
        expect(fatal(eq(shown_again(again.text, what_was_hidden(again.text, text, kKey)), text))) << round << ": " << again.text;
        // What a mark is made of may be a word of the text as well: it is what stands between them that counts.
        auto between = again.text;
        for (const auto& s : again.found)
            for (std::size_t at = 0; (at = between.find(s.mark)) != between.npos;) between.replace(at, s.mark.size(), "\1");
        for (const auto& s : out.found)    // what is shorter is looked for nowhere else
            if (s.value.size() >= 4) expect(fatal(!between.contains(s.value))) << round << ": " << s.value << " in " << again.text;
    }
}};

UTest Secrets__OrdinaryCodeUnderSuchNamesStays{"Secrets.OrdinaryCodeUnderSuchNamesStays", tag{"run"}, clause{"RUN-SECRETS"}, [] {
    for (const auto text : {
             "std::string password = read_line();", "const token = process.env.GITHUB_TOKEN;", "let secret: Vec<u8> = Vec::new();",
             "struct Login { std::string password; std::uint64_t token_count; };", "if (token == other_token) return nullptr;",
             "token = lexer.next();", "self.token = token", "auth_token: str = None", "secret_key: uint64_t,", "password: String",
             "{\"password\": \"\"}", "label: { password: \"Password\" }", "kind = { Token = \"Identifier\" }", "PASSWORD=$OTHER", "API_TOKEN=${{ secrets.TOKEN }}",
             "API_KEY=<your key>", "PASSWORD=********", "max_tokens: 4096", "\"js-tokens\": \"^4.0.0\"", "ID_TOKEN:\"IdToken\"", "token_file = \"/etc/token\"",
             "PWD=/home/dev/project", "PUBLIC_KEY=ssh-ed25519", "// the password of the account", "Set a password to continue.",
             "see https://example.org/a:b/c@d and git@example.org:me/repo.git", "password=password,", "    password=password, user=user)",
             "primary_key=user.id,", "    primary_key=user.id, index=True)", "SORT_KEY=created_at", "CACHE_KEY=deps-v2", "CACHE_KEY=\"deps-v2\"", "PARTITION_KEY=12345678",
             "const accessToken = response2", "token: previousToken2", "api_key = settings2", "PASSWORD=args.password", "secret_key=deploy-main"})
        expect(eq(taken(text), Words{})) << text;
}};

UTest Secrets__WhatLooksRandomIsHidden{"Secrets.WhatLooksRandomIsHidden", tag{"run"}, clause{"RUN-SECRETS"}, [] {
    for (const auto& text : {kRandom, "key \"" + kRandom + "\" here", "X=" + kRandom, "- " + kRandom + "\n"}) expect(eq(taken(text), Words{kRandom})) << text;
}};

UTest Secrets__DigestsIdentifiersAndPicturesStay{"Secrets.DigestsIdentifiersAndPicturesStay", tag{"run"}, clause{"RUN-SECRETS"}, [] {
    for (const auto text : {
             "commit 8204994e1c0a4f7b9d3e2a1b0c9d8e7f6a5b4c3d", "checksum = \"e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855\"",
             "id: 550e8400-E29B-41d4-a716-446655440000", "\"integrity\": \"sha512-9Qf1Zk3mXb7Lr2Tq8Wn4Ys6Vd0Hc5Pg1Ja3Ue7Io9Ks2Ml4Np6Rt8Bv0Dx==\",",
             "resolved \"https://registry.yarnpkg.com/left-pad/-/left-pad-1.3.0.tgz#5b8a3a7765dfe001261dde915589e782f8c94d1e\"",
             "golang.org/x/net v0.17.0 h1:pVaXccu2ozPjCXewfr1S7xza/zcXTity9cCdXQYSjIM=", "from = \"sha256:18b4e3ee33da4d5cf2e9e3cd59d35a46b3f2a1e8\"",
             "<img src=\"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJ\">", "ssh-rsa AAAAB3NzaC1yc2EAAAADAQABAAABgQC7vJTUt9Us8cKj",
             "const alphabet = \"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/\";",
             "getElementsByTagNameNS2AndThenSome3OtherThings", "target/x86_64-openkal/712878520062ddc8/obj/luban.run.model", "id=\"image-clipPath-S80LjWFRAcMYFlE8zdY4w\"",
             "aGVsbG8gd29ybGQgdGhpcyBpcyBhIGxvbmcgbGluZSBvZiBCQVNFNjQ0\nbnVt1kZXIgYW5kIGl0IGdvZXMgb24gb24gb24gb24gb24gb24gb24gb24\n"})
        expect(eq(taken(text), Words{})) << text;
}};

UTest Secrets__TheSameSecretHasTheSameMark{"Secrets.TheSameSecretHasTheSameMark", tag{"run"}, clause{"RUN-SECRETS"}, [] {
    const std::string text = "A_TOKEN=" + kRandom + "\nB_TOKEN=0ther-v4lue-1\nagain " + kRandom + "\n";
    const auto        one  = hidden(text, kKey);
    expect(fatal(eq(one.found.size(), std::size_t{2})));
    expect(eq(one.text, std::format("A_TOKEN={0}\nB_TOKEN={1}\nagain {0}\n", one.found[0].mark, one.found[1].mark)));
    expect(hidden(kRandom, kKey).found[0].mark == one.found[0].mark) << "in any text";
    expect(hidden(kRandom, "another key").found[0].mark != one.found[0].mark) << "by the key of this machine";
    expect(eq(shown(one.text), one.text)) << "a mark is no secret";
    // RFC 4231, the second case: a mark is HMAC-SHA-256 under the key.
    expect(eq(hidden("PASSWORD=what do ya want for nothing?", "Jefe").text, "PASSWORD=<secret:key:5bdc>"));

    expect(eq(shown_again(one.text, one.found), text));
    const auto moved = "new: line\n" + one.found[1].mark + one.found[0].mark + "\n";
    expect(eq(shown_again(moved, one.found), "new: line\n0ther-v4lue-1" + kRandom + "\n"));
    auto touched = one.found[0].mark;
    touched.insert(touched.size() - 1, "0");
    expect(eq(shown_again(touched, one.found), touched)) << "one that was changed stands for nothing";
    expect(eq(marks_in(one.text + touched + " <secret:x> <secret:a:zz>"), Words{one.found[0].mark, one.found[1].mark, touched}));
}};

UTest Secrets__AMarkGrowsWhereTwoWouldBeTheSame{"Secrets.AMarkGrowsWhereTwoWouldBeTheSame", tag{"run"}, clause{"RUN-SECRETS"}, [] {
    std::string text;
    for (int i = 0; i < 3000; ++i) text += std::format("PASSWORD=pw{}x9\n", i);
    const auto            out = hidden(text, kKey);
    std::set<std::string> marks;
    for (const auto& s : out.found) marks.insert(s.mark);
    expect(eq(out.found.size(), std::size_t{3000}) && eq(marks.size(), std::size_t{3000}));
    expect(std::ranges::any_of(out.found, [](const Secret& s) { return s.mark.size() > std::string_view{"<secret:key:0000>"}.size(); }));
    expect(eq(shown_again(out.text, out.found), text));
    expect(eq(what_was_hidden(out.text, text, kKey).size(), std::size_t{3000}) && eq(shown_again(out.text, what_was_hidden(out.text, text, kKey)), text));
}};

// What hid a secret may know it no more: the two texts tell what each mark stood for.
UTest Secrets__WhatWasHiddenIsToldByTheTexts{"Secrets.WhatWasHiddenIsToldByTheTexts", tag{"run"}, clause{"RUN-SECRETS"}, [] {
    const auto rules = read_secret_rules("form = [{ kind = \"mine\", begins = \"zz\", least = 8 }]\n");
    expect(fatal(rules.has_value()));
    const std::string text = "ONE=zzone-two=three\nPASSWORD=\"a=b=c\"\n<secret:key:0000> zzlast-one";
    const auto given = hidden(text, kKey, *rules);
    const auto found = what_was_hidden(given.text, text, kKey);
    expect(eq(found.size(), given.found.size()) && eq(shown_again(given.text, found), text)) << given.text;
    expect(what_was_hidden("other <secret:key:0000>", text, kKey).empty() && what_was_hidden(text, text, kKey).empty());
}};

UTest Secrets__RulesOfOnesOwn{"Secrets.RulesOfOnesOwn", tag{"run"}, clause{"RUN-SECRETS"}, [] {
    const auto own = read_secret_rules("names = [\"magic\"]\nform = [{ kind = \"acme\", begins = \"acme_\", least = 16 }]\n");
    expect(fatal(own.has_value()));
    expect(eq(hidden("magic = s3cr3tpw and acme_ABC123def456", kKey, *own).found.size(), std::size_t{2}));
    // A mark is read again by what it is made of: a kind that is longer than one can be is none.
    const auto longer = read_secret_rules("form = [{ kind = \"acme-internal-deployment-service-token\", begins = \"acme_\", least = 12 }]\n");
    expect(!longer.has_value() && longer.error().front().what.contains("longer than 32")) << (longer ? "it was read" : longer.error().front().what);
    const auto wrong = read_secret_rules("form = [{ kind = \"a b\", least = 2 }]\nnmaes = []\n");
    expect(fatal(!wrong.has_value()));
    expect(wrong.error().size() >= 3u && wrong.error().front().where.starts_with("secrets.toml: "));
}};

UTest Secrets__TheKeyIsMadeOnce{"Secrets.TheKeyIsMadeOnce", tag{"run"}, clause{"RUN-SECRETS"}, [] {
    const Home home {plain(fs::canonical(temp_dir()).string()) + "/luban", "/home/dev"};
    const auto key = secrets_key(home);
    expect(fatal(key.has_value())) << (key ? "" : key.error());
    expect(eq(key->size(), std::size_t{32}) && secrets_key(home) == key);
    std::size_t beside = 0;
    for ([[maybe_unused]] const auto& one : fs::directory_iterator{home.root}) ++beside;
    expect(eq(beside, std::size_t{1}));
}};

UTest Secrets__ALongTextAndAHostileOneAreFast{"Secrets.ALongTextAndAHostileOneAreFast", tag{"run"}, clause{"RUN-SECRETS"}, [] {
    const auto timed = [](std::string_view unit, std::size_t size) {
        std::string text;
        while (text.size() < size) text += unit;
        const auto began = std::chrono::steady_clock::now();
        const auto out   = hidden(text, kKey);
        expect(!shown_again(out.text, out.found).empty());
        return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - began);
    };
    expect(timed("    const auto token = next(line); // " + kRandom.substr(0, 20) + " /etc/x\n", 100'000) < std::chrono::seconds{1});
    for (const auto unit : {"a=", "password=", "token=\"", ":", "://", "sk-", "eyJ-", "-----BEGIN ", "-----BEGIN A-----", "password ", "<secret:", "Aa1", "x ",
                            "Zq8Rk2Lm9Tx4Wb7Nc1Pv6Hj3Ds5Fg0Ay8Ue2 ", "                                        a="})
        expect(timed(unit, 200'000) < std::chrono::seconds{3}) << unit;
}};

UTest Secrets__TheSourcesAndLockFilesOfThisTreeStay{"Secrets.TheSourcesAndLockFilesOfThisTreeStay", tag{"run"}, clause{"RUN-SECRETS"}, [] {
    const auto run = fs::path{std::source_location::current().file_name()}.parent_path().parent_path().parent_path().parent_path();
    std::error_code none;
    if (!fs::is_directory(run, none)) skip("this image runs where its sources are not");
    std::size_t files = 0;
    for (fs::recursive_directory_iterator it{run}, end; it != end; ++it) {
        const auto name = it->path().filename().string();
        // Cases hold keys of their own making.
        if (name == "target" || name == "tests") {
            it.disable_recursion_pending();
            continue;
        }
        const auto extension = it->path().extension();
        if (!it->is_regular_file() || (extension != ".cppm" && extension != ".toml" && extension != ".lock")) continue;
        const auto text = read_file(it->path());
        expect(fatal(text.has_value() && text->has_value())) << it->path().string();
        ++files;
        for (const auto& s : hidden(**text, kKey).found) expect(false) << std::format("{}: {}", it->path().string(), s.value.substr(0, 40));
    }
    expect(files > 30u) << run.string();
}};

// Archives: what is written is read again as it was, and one that somebody else made does nothing but what it may.
import std;
import luban.image;
import luban.image.tar;
import mcpplibs.mtest;
import mcpplibs.os.fs;

using namespace mcpplibs::mtest;
using namespace luban;
namespace os = mcpplibs::os;
namespace fs = std::filesystem;
using Kind = Entry::Kind;

namespace {
std::string read(const fs::path& file) {
    std::ifstream in{file, std::ios::binary};
    return {std::istreambuf_iterator<char>{in}, {}};
}
void write(const fs::path& file, std::string_view text) {
    fs::create_directories(file.parent_path());
    std::ofstream{file, std::ios::binary} << text;
}
// Whatever is in it: the writer takes any name.
fs::path archive(const Listing& of) {
    static int n = 0;
    const auto    file = temp_dir() / std::format("{}.tar", ++n);
    std::ofstream out{file, std::ios::binary};
    TarWriter     to{out};
    for (const auto& e : of) expect(to.add(e).has_value()) << e.at;
    expect(to.end().has_value());
    return file;
}
// Its first header with these bytes at a place, and right again otherwise.
fs::path altered(const fs::path& file, std::size_t at, std::string_view with) {
    auto text = read(file);
    text.replace(at, with.size(), with);
    text.replace(148, 8, "        ");
    unsigned sum = 0;
    for (const char c : std::string_view{text}.substr(0, 512)) sum += static_cast<unsigned char>(c);
    text.replace(148, 7, std::format("{:06o}", sum) + '\0');
    write(file, text);
    return file;
}
std::string why_not(const fs::path& file, const fs::path& into) {
    const auto done = unpack(file, "in", into);
    return done ? "" : done.error();
}
}  // namespace

UTest Archives__WhatIsWrittenIsReadAgain{"Archives.WhatIsWrittenIsReadAgain", tag{"image"}, clause{"SYSTEM-CARRY"}, [] {
    const std::string far(150, 'f'), deep = std::format("in/{}/{}", std::string(90, 'd'), far);
    const auto        file = archive({{.kind = Kind::directory, .at = "in", .mode = 0755}, {.at = "in/a", .text = "one\n", .mode = 0640, .user = 1000, .time = 1234}, {.at = "in/none", .mode = 0444},
                                      {.kind = Kind::directory, .at = "in/" + std::string(90, 'd'), .mode = 0700}, {.at = deep, .text = std::string(2000, 'x')}, {.kind = Kind::link, .at = "in/" + std::string(90, 'd') + "/up", .text = "../a"},
                                      {.kind = Kind::link, .at = "in/long", .text = "/" + far}, {.at = "other/b", .text = "two"}});
    auto reader = TarReader::open(file);
    expect(fatal(reader.has_value()));
    std::vector<std::string> names;
    while (const auto e = reader->next()) {
        if (!*e) break;
        names.push_back((*e)->at);
        if ((*e)->at == "in/a") expect((*e)->mode == 0640 && (*e)->user == 1000 && (*e)->time == 1234 && reader->text(100) == "one\n");
        if ((*e)->at == "in/long") expect(eq((*e)->text, "/" + far));
    }
    expect(eq(names.size(), 8uz) && eq(names[4], deep) && eq(names.back(), "other/b"));
    const auto into = temp_dir() / "into";
    const auto done = unpack(file, "in", into);
    expect(fatal(done.has_value())) << (done ? "" : done.error());
    expect(eq(read(into / "a"), "one\n") && eq(read(into / deep.substr(3)).size(), 2000uz) && fs::exists(into / "none") && !fs::exists(into / "b") && !fs::exists(into / "other"));
    expect(eq(fs::read_symlink(into / std::string(90, 'd') / "up").string(), "../a"));
}};

UTest Archives__OneThatIsHostileIsRefused{"Archives.OneThatIsHostileIsRefused", tag{"image"}, clause{"SYSTEM-CARRY"}, [] {
    const auto into = temp_dir() / "into", outside = temp_dir() / "outside";
    write(outside / "kept", "kept");
    const auto refused = [&](const Listing& of, std::string_view why) {
        const auto said = why_not(archive(of), into);
        expect(said.contains(why)) << of.back().at << " " << said;
        expect(!fs::exists(temp_dir() / "x") && eq(read(outside / "kept"), "kept"));
    };
    for (const auto* name : {"/etc/x", "in/../../x", "../x", "in/..", "in//x", "in\\..\\x"}) refused({{.at = name, .text = "x"}}, "leaves the directory");
    // It would leave the directory once the part of the name before it is gone, or already does.
    for (const auto* to : {"../../outside", "../..", "a/../../.."}) refused({{.kind = Kind::link, .at = "in/x", .text = to}}, "leaves the directory");
    refused({{.kind = Kind::link, .at = "in/x", .text = "../y"}}, "leaves the directory");
    refused({{.kind = Kind::console, .at = "in/x"}}, "no file, no directory and no link");
    expect(why_not(altered(archive({{.at = "in/x"}}), 156, "1"), into).contains("no file, no directory"));    // another name of a file
    expect(why_not(altered(archive({{.at = "in/x"}}), 156, "6"), into).contains("no file, no directory"));    // a pipe
    // What says it is longer than all there is, in either way a length is written.
    for (const std::string_view size : {std::string_view{"77777777777\0", 12}, std::string_view{"\x80\0\0\0\x7f\xff\xff\xff\xff\xff\xff\xff", 12}, std::string_view{"\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff", 12}})
        expect(why_not(altered(archive({{.at = "in/x", .text = "x"}}), 124, size), into).contains("longer than the archive"));
    write(temp_dir() / "cut.tar", read(archive({{.at = "in/x", .text = std::string(5000, 'x')}})).substr(0, 2048));
    expect(why_not(temp_dir() / "cut.tar", into).contains("longer than the archive"));
    // Between two of its files is no better a place.
    write(temp_dir() / "cut.tar", read(archive({{.at = "in/x"}, {.at = "in/y"}})).substr(0, 512));
    expect(why_not(temp_dir() / "cut.tar", into).contains("cut short"));
    write(temp_dir() / "none.tar", std::string(2000, 'n'));
    expect(why_not(temp_dir() / "none.tar", into).contains("no archive") && why_not(temp_dir() / "gone.tar", into).contains("is not there"));
}};

UTest Archives__NothingIsWrittenThroughALink{"Archives.NothingIsWrittenThroughALink", tag{"image"}, clause{"SYSTEM-CARRY"}, [] {
    const auto into = temp_dir() / "into", outside = temp_dir() / "outside";
    write(outside / "kept", "kept");
    fs::create_directories(into);
    if (!os::fs::create_link(outside.string(), into / "there", true)) skip("no link can be made here");
    // One that was there: it is replaced, and what it led to is as it was.
    expect(eq(why_not(archive({{.at = "in/there/kept", .text = "mine"}}), into), ""));
    expect(eq(read(outside / "kept"), "kept") && eq(read(into / "there/kept"), "mine") && !fs::is_symlink(into / "there"));
    // One that the archive brings itself is not replaced: the archive says two things of that name.
    expect(why_not(archive({{.kind = Kind::link, .at = "in/its", .text = outside.string()}, {.at = "in/its/kept", .text = "mine"}}), temp_dir() / "a").contains("`in/its` twice"));
    expect(eq(read(outside / "kept"), "kept"));
}};

UTest Archives__NoNameIsWrittenTwice{"Archives.NoNameIsWrittenTwice", tag{"image"}, clause{"SYSTEM-CARRY"}, [] {
    const auto outside = temp_dir() / "outside";
    write(outside / "kept", "kept");
    int        n = 0;
    const auto said = [&](const Listing& of) { return why_not(archive(of), temp_dir() / std::format("into{}", ++n)); };
    const Entry file {.at = "in/x", .text = "one", .mode = 04777}, link {.kind = Kind::link, .at = "in/x", .text = (outside / "kept").string()}, directory {.kind = Kind::directory, .at = "in/x", .mode = 0755};
    // What a file's permissions are said to be would be those of where the link leads.
    const auto before = fs::status(outside / "kept").permissions();
    expect(said({file, link}).contains("`in/x` twice") && fs::status(outside / "kept").permissions() == before);
    for (const auto& [first, then] : {std::pair{file, file}, {link, file}, {link, link}, {directory, file}, {directory, link}, {file, directory}, {link, directory}})
        expect(said({first, then}).contains("twice")) << n;
    expect(said({{.at = "in/x/y"}, file}).contains("twice") && said({file, {.at = "in/x/y"}}).contains("twice"));
    // A directory may be said twice.
    expect(eq(said({directory, {.at = "in/x/y"}, directory}), "") && eq(read(outside / "kept"), "kept"));
}};

UTest Archives__WhatIsNoSystemIsSaid{"Archives.WhatIsNoSystemIsSaid", tag{"image"}, clause{"SYSTEM-CARRY"}, [] {
    const auto says = [](const Listing& of) {
        const auto is = read_portable(archive(of));
        return is ? "is " + is->name : is.error().front().what;
    };
    const std::string layers = R"("lineage":{"layers":[{"ref":"luban:tiny@2","index":"xim","manifest":{"packages":["xim:shell@1"]}}]},"packages":["xim:shell@1"])";
    expect(says({{.at = "a", .text = "x"}}).contains("no system"));
    expect(says({{.at = "manifest.json", .text = "{"}}).contains("no system") && says({{.at = "manifest.json", .text = R"({"format":"other"})"}}).contains("no system"));
    expect(says({{.at = "manifest.json", .text = R"({"format":"luban-environment","version":9,"name":"box"})"}}).contains("newer luban"));
    expect(says({{.at = "manifest.json", .text = R"({"format":"luban-environment","version":2,"name":"box"})"}}).contains("none of luban's editions"));
    const Entry good{.at = "manifest.json", .text = R"({"format":"luban-environment","version":2,"name":"box",)" + layers + "}"};
    expect(eq(says({good}), "is box") && says({good, good}).contains("twice") && says({good, {.at = "../x", .text = "x"}}).contains("leaves the directory"));
    // As luban wrote them before: what it is made from, by its edition, and each program with the package it came from.
    const auto old = read_manifest(Json::parse(R"({"version":1,"name":"old","edition":{"ref":"my:os@1","index":"mine","chain":["luban:tiny@2"],"chain_index":["xim"]},
        "packages":{"make":{"active":"4.3","installed":["4.3"]},"cc":"xim:15"},"providers":{"make":{"4.3":"xim:make@4.3"}},"settings":{"mode":"run"},"policy":{"isolation":{"net":"none"}}})"));
    expect(eq(old.name, "old") && eq(old.lineage.layers.size(), 2uz) && eq(old.lineage.layers[1].ref, "luban:tiny@2") && eq(old.packages, std::vector<std::string>{"xim:cc@15", "xim:make@4.3"}) && !old.policy.empty());
}};

UTest Archives__OnlyWhatAStoreHasIsCarried{"Archives.OnlyWhatAStoreHasIsCarried", tag{"image"}, clause{"SYSTEM-CARRY"}, [] {
    const Entry manifest{.at = "manifest.json", .text = R"({"format":"luban-environment","version":2,"name":"box","lineage":{"layers":[{"ref":"luban:tiny@2","index":"xim","manifest":{}}]},"packages":[]})"};
    const auto  says = [&](const Entry& one) {
        const auto is = read_portable(archive({manifest, one}));
        return is ? std::string{} : is.error().front().what;
    };
    const auto directory = [](std::string at) { return Entry{.kind = Kind::directory, .at = std::move(at), .mode = 0755}; };
    const auto link      = [](std::string at) { return Entry{.kind = Kind::link, .at = std::move(at), .text = "/elsewhere"}; };
    const auto file      = [](std::string at) { return Entry{.at = std::move(at), .text = "x"}; };
    // What xlings would follow to a directory of this computer, and names that are something else in a home.
    for (const auto& one : {link("payloads"), link("payloads/xim-x-gift"), link("payloads/xim-x-gift/1"), link("index/xim-pkgindex"), link("index/more")}) expect(says(one).contains("only a directory")) << one.at;
    for (const auto& one : {file("payloads/xim-x-gift"), file("payloads/xim-x-gift/1"), file("index/xim-pkgindex"), file("index/versions.json")}) expect(says(one).contains("only a directory")) << one.at;
    for (const std::string at : {"payloads/gift", "payloads/-x-gift", "payloads/xim-x-", "payloads/.a-x-b", "payloads/xim-x-a/.1", "payloads/xim-x-a/1.offline", "index/xpkgs", "index/runtimedir", "index/.git", "index/versions.json",
                                 "index/bound", "index/a b", "index/xim-pkgindex.offline", "payloads/gift/1/bin"})
        expect(says(directory(at)).contains("only a directory")) << at;
    // And what an export has.
    for (const auto& one : {directory("payloads/xim-x-a/1.2"), directory("payloads/compat-x-b.c/1"), link("payloads/xim-x-a/1/lib"), file("payloads/xim-x-a/1/.xpkg-install.json"), directory("index/xim-pkgindex"),
                            directory("index/xim-index-repos"), directory("index/my_index-2.d"), file("index/xim-index-repos/xim-indexrepos.json"), link("index/xim-pkgindex/pkgs")})
        expect(eq(says(one), "")) << one.at;
}};

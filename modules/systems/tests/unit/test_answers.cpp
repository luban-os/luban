// What xlings says is read line by line, and what an index offers is made of it.
import std;
import luban.systems;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban;

UTest Answers__ALineIsToldKeptOrLeftOut{"Answers.ALineIsToldKeptOrLeftOut", tag{"systems"}, clause{"SYSTEM-MAKE"}, [] {
    Heard heard;
    const auto step = heard.line(R"({"kind":"progress","message":"installed xim:glibc@2.44.3","percent":0.8,"phase":"configure"})");
    expect(fatal(step.has_value())) << "a step is told";
    expect(eq(step->text, "installed glibc") && step->part > 0.79 && step->part < 0.81 && !step->counted);
    expect(heard.line(R"({"kind":"progress","message":"x","percent":42})")->part < 0.43);
    const auto fetches = heard.line(R"({"kind":"data","dataKind":"download_progress","payload":{"files":[{"name":"xim:a@1","downloadedBytes":5000000.0,"totalBytes":10000000.0,"started":true,"finished":false},{"name":"b","finished":true,"started":true}]}})");
    expect(fatal(fetches.has_value()));
    expect(eq(fetches->text, "5 of 10 MB  fetching a") && eq(fetches->part, 0.5) && fetches->counted);
    // While the size of one is not known there is no total, and no share of it.
    const auto unknown = heard.line(R"({"kind":"data","dataKind":"download_progress","payload":{"sizesReady":false,"files":[{"name":"xim:a@1","downloadedBytes":5000000.0,"totalBytes":10000000.0,"started":true},{"name":"b","totalBytes":0.0}]}})");
    expect(unknown && eq(unknown->text, "5 MB  fetching a") && unknown->part < 0 && unknown->counted);
    // One share is told at a time, that of all of it.
    const auto unpacks = heard.line(R"({"kind":"progress","message":"xim:c@3 extracting 41%","percent":0.5,"phase":"extract"})");
    expect(unpacks && eq(unpacks->text, "extracting c") && eq(unpacks->part, 0.5) && !unpacks->counted);
    expect(eq(heard.line(R"({"kind":"progress","message":"preparing box's own home: [xlings] init ok","percent":0.0})")->text, "preparing box's own home"));
    const auto warns = heard.line(R"({"kind":"log","level":"warn","message":"one line\nand more"})");
    expect(warns && warns->kind == Progress::Kind::note && warns->text == "one line");
    // What is no line of the interface is nothing, and ends nothing.
    for (const auto* odd : {"", "a line", "[]", "{", R"({"kind":3})", R"({"kind":"data"})", R"({"kind":"log","level":"debug","message":"x"})"}) expect(!heard.line(odd)) << odd;
    // Data is an object, or the text of one.
    expect(!heard.line(R"({"kind":"data","dataKind":"subos_plan","payload":"{\"layers\":[]}"})") && heard.last("subos_plan")->is_object() && !heard.last("other"));
    expect(!heard.line(R"({"kind":"error","code":"E","message":"it is not there\n  searched","hint":"xlings subos remove box"})"));
    expect(fatal(eq(heard.wrong().size(), 1uz)));
    expect(eq(heard.wrong()[0].what, "says: it is not there") && eq(heard.wrong()[0].help, "luban rm box"));
    expect(!heard.status());
    heard.line(R"({"exitCode":2,"kind":"result"})");
    expect(heard.status() == std::optional{2});
}};

UTest Answers__WhatIsOfferedIsLubansOwnFirst{"Answers.WhatIsOfferedIsLubansOwnFirst", tag{"systems"}, clause{"SYSTEM-SEARCH"}, [] {
    const auto packages = Json::parse(R"([
        {"namespace":"subos","name":"luban-core","index":"xim","version":"1","status":"stable","archs":["x86_64"]},
        {"namespace":"luban","name":"core","index":"xim","version":"2","status":"stable","archs":["x86_64","arm64"],"description":"all of it","keywords":["toolchain"]},
        {"namespace":"luban","name":"core","index":"mine","version":"9","status":"stable"},
        {"namespace":"my","name":"os","index":"mine","version":"1","archs":["riscv64"]},
        {"namespace":"luban","name":"old","index":"xim","status":"deprecated"},
        {"namespace":"luban","name":"","index":"xim"}, 7])");
    const auto all = read_offers(packages, "x86_64");
    expect(fatal(eq(all.size(), 3uz)));
    // An edition has one name, and is luban's by the index it comes from, whatever another calls its own.
    expect(eq(all[0].ref, "luban:core") && all[0].official && eq(all[0].version, "2") && all[0].cannot.empty());
    expect(eq(all[1].index, "mine") && !all[1].official && !all[2].official && all[2].cannot.contains("x86_64"));
    expect(about(all[0], "TOOL") && about(all[0], "") && !about(all[2], "tool"));
    const Offers offers {all, read_offers(Json::parse(R"([{"namespace":"luban","name":"kde","index":"xim","extensions":{"luban":{"tier":4,"gpu":"better"}}},{"namespace":"luban","name":"labwc","index":"xim","extensions":{"luban":{"tier":2}}}])"), "x86_64")};
    expect(eq(offers.desktops[0].name, "labwc") && offers.desktops[1].weight == std::optional{4} && eq(offers.desktops[1].gpu, "better"));
    for (const auto& [called, is] : {std::pair{"core", "luban:core"}, {"core@1.2", "luban:core@1.2"}, {"luban-core", "luban:core"}}) expect(eq(edition(offers, called).value_or("none"), is)) << called;
    expect(edition(offers, "kde").error().help == "--desktop kde" && edition(offers, "nothing").error().help == "core" && edition(offers, "my:os").error().help == "--xpkg my:os");
}};

UTest Answers__ALineageSaysWhoseItIs{"Answers.ALineageSaysWhoseItIs", tag{"systems"}, clause{"SYSTEM-AGREE"}, [] {
    const auto lubans = read_lineage(Json::parse(R"({"layers":[{"ref":"luban:tiny@2","index":"xim","manifest":{"luban":{"settings":{"login_shell":"/bin/sh"}}}},{"ref":"luban:nano@1","index":"xim","manifest":{}}],"packages":["xim:busybox@1"]})"));
    expect(eq(lubans.title(), "Luban tiny 2") && lubans.os_release().empty() && lubans.beyond().empty() && eq(lubans.setting("login_shell"), "/bin/sh"));
    expect(agreement_key(lubans, {}).empty() && lubans.needs().empty());

    auto mine = read_lineage(Json::parse(R"({"layers":[{"ref":"my:os@1.0","index":"mine","manifest":{"packages":["my:tool@1"],"policy":"my:open","luban":{"os":{"name":"My \"OS"},"requires":["root-layout>=2","gpu"]}}},{"ref":"luban:tiny@2","index":"xim","manifest":{}}]})"));
    expect(eq(mine.title(), "My \"OS 1.0 (Luban tiny)") && mine.base() && mine.needs().empty());
    expect(mine.os_release().contains("ID=my--os\n") && mine.os_release().contains("NAME=\"My OS\"\n")) << mine.os_release();
    const auto beyond = mine.beyond();
    expect(eq(beyond.size(), 3uz) && beyond[1].contains("my:tool@1") && beyond[2].contains("my:open"));
    // What is agreed to is this and nothing else: another version, another content, another package beside it asks anew.
    const auto key = agreement_key(mine, {});
    expect(!key.empty() && eq(agreement_key(mine, std::vector<Extra>{{"luban:kde@1", "xim", true}}), key));
    expect(ne(agreement_key(mine, std::vector<Extra>{{"my:other@1", "mine", false}}), key));
    mine.layers[0].manifest["packages"].push_back("my:more@1");
    expect(ne(agreement_key(mine, {}), key));
    mine.layers[0].manifest["luban"]["requires"].push_back("root-layout>=3");
    expect(eq(mine.needs(), "root-layout>=3"));
    // One that calls itself luban's and comes from elsewhere is not.
    const auto other = read_lineage(Json::parse(R"({"layers":[{"ref":"luban:tiny@2","index":"mine","manifest":{}}]})"));
    expect(!other.base() && !agreement_key(other, {}).empty());
}};

UTest Answers__ANameOfASystemMeansNothingElse{"Answers.ANameOfASystemMeansNothingElse", tag{"systems"}, clause{"SYSTEM-MAKE"}, [] {
    for (const auto* good : {"box", "Box-2", "a.b_c"}) expect(Systems::can_be_called(good).has_value()) << good;
    for (const auto* bad : {"", ".box", "-box", "12", "a/b", "../x", "a b", "direct", "confined", "machine", "default", "current", "host", "none", "x\ny"}) expect(!Systems::can_be_called(bad).has_value()) << bad;
    expect(!Systems::can_be_called(std::string(65, 'a')).has_value());
    const auto named = Named::of("xim:gcc@16.1.0");
    expect(eq(named.index_name, "xim") && eq(named.name, "gcc") && eq(named.version, "16.1.0") && eq(named.whole(), "xim:gcc@16.1.0") && eq(Named::of("gcc").whole(), "gcc"));
}};

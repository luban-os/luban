// The pages of help, in both languages: each says all it has to in each, every example can be given as it is, and what is used daily fits
// a window.
import std;
import luban.i18n;
import luban.cli.chinese;
import luban.cli.chinese_answers;
import luban.cli.completion;
import luban.cli.help;
import luban.cli.language;
import luban.home.terms;
import mcpplibs.cliui.help;
import mcpplibs.cliui.block;
import mcpplibs.cliui.screen;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban;
namespace ui = mcpplibs::cliui;

namespace {

using Words = std::vector<std::string>;

struct In {
    explicit In(std::string language) { speak_chinese(), i18n::set_language(std::move(language)); }
    ~In() { i18n::set_language("en"); }
    In(const In&) = delete;
};

std::string drawn(const Page& page, int width = 0) { return ui::help::draw(page, ui::Room{.width = width, .height = 50, .terminal = width != 0}); }

// Every command is listed, also the experiments.
struct With_experiments {
    With_experiments() { list_with({"move"}); }
    ~With_experiments() { list_with({}); }
    With_experiments(const With_experiments&) = delete;
};

// All commands, by their words.
Words commands() {
    Words out;
    for (const auto& c : tree().children) {
        out.push_back(c.name);
        for (const auto& child : c.children) out.push_back(std::format("{} {}", c.name, child.name));
    }
    return out;
}

std::vector<Page> pages() {
    std::vector<Page> out {beginning({.runs = 1, .questions = 1, .notices = 1, .undecided = {7}}), overview(false), overview(true)};
    for (const auto& g : tree().groups) out.push_back(*page_of_category(g.name)), out.push_back(*page_of_category(g.name, true));
    for (const auto& words : commands()) out.push_back(page_of_command(words, true)), out.push_back(page_of_command(words, false));
    return out;
}

// What a page says in a person's words: what is typed is none of it.
void texts_of(const Page& page, std::set<std::string>& out) {
    const auto put = [&](std::string_view text) {
        for (const auto part : std::views::split(text, '\n'))
            if (const std::string one {std::string_view{part}}; !one.empty()) out.insert(one);
    };
    put(page.about), put(page.usage_heading), put(page.examples_heading);
    if (std::ranges::any_of(tree().groups, [&](const auto& g) { return i18n::tr(g.heading) == page.title; })) put(page.title);
    for (const auto& e : page.examples) put(e.purpose);
    for (const auto& n : page.next)
        if (!n.command.ends_with("<category>")) put(n.purpose);    // their names are what is typed
    for (const auto* groups : {&page.groups, &page.options})
        for (const auto& g : *groups) {
            put(g.heading);
            for (const auto& e : g.entries) put(e.text), put(e.tag);
        }
}
std::set<std::string> texts() {
    std::set<std::string> out;
    texts_of(page_of_command("move", false), out);    // one that is off says how it is turned on
    const With_experiments all;
    for (const auto& page : pages()) texts_of(page, out);
    // What the shell shows beside a name it completes.
    for (const auto of : {kOfLuban, kOfYours, kSystem, kAgent, kShell, kLanguage, kSpareCopy, kExperiment}) out.emplace(i18n::tr(of));
    // And of each way a line does not read.
    for (const Words& wrong : std::vector<Words>{{"entr"}, {"--al"}, {"node", "x"}, {"run", "--agnet"}, {"ps", "--all=x"}, {"run", "--memory"}, {"allow"}, {"show", "1", "2"}}) out.insert(read_line(wrong).error_or(Misread{"it reads"}).what);
    return out;
}

bool has_chinese(std::string_view text) { return std::ranges::any_of(text, [](char c) { return static_cast<unsigned char>(c) >= 0xe3 && static_cast<unsigned char>(c) <= 0xe9; }); }

// A line as a shell takes it apart, as far as the examples need it.
Words taken_apart(std::string_view line) {
    Words out {""};
    bool  quoted = false;
    for (const char c : line)
        if (c == '"') quoted = !quoted;
        else if (c == ' ' && !quoted) out.emplace_back();
        else out.back() += c;
    return out;
}

}  // namespace

UTest Help__EveryTextIsInChineseToo{"Help.EveryTextIsInChineseToo", tag{"run"}, clause{"RUN-HELP"}, [] {
    const In chinese {"zh"};
    std::string without;
    for (const auto& text : texts())
        if (!has_chinese(text) && text != "Agent") without += "\n" + text;
    expect(without.empty()) << "is not in Chinese:" << without;
}};

// What nothing says any more is no text of the help: it was changed in English, and not here.
UTest Help__NoTranslationIsLeftBehind{"Help.NoTranslationIsLeftBehind", tag{"run"}, clause{"RUN-HELP"}, [] {
    const In english {"en"};
    const auto said = texts();
    std::string left;
    std::set<std::string_view> once;
    for (const auto& [key, text] : i18n::catalogue("luban", "zh")) {
        if (!once.insert(key).second) left += std::format("\ntwice: {}", key);
        const auto english = std::string{i18n::tr(key)};
        const auto fixed   = english.substr(0, english.find('{'));
        if (std::ranges::none_of(said, [&](const auto& one) { return fixed.size() == english.size() ? one == english : one.starts_with(fixed); })) left += std::format("\n{}", key);
    }
    expect(left.empty()) << "nothing says this:" << left;
}};

// The marks of a text no person wrote: words that say nothing, slogans, calques, dashes for decoration.
UTest Help__TheChineseIsPlain{"Help.TheChineseIsPlain", tag{"run"}, clause{"RUN-HELP"}, [] {
    constexpr std::string_view marks[] = {"——", "！", "不仅", "而且", "进行", "实现", "提供", "旨在", "致力", "赋能", "高效", "轻松", "强大", "无缝", "一站式", "便捷", "确保", "相关", "对于", "基于", "您", "从而", "以便", "能够", "进一步", "值得注意", "总之", "帮助您", "全面", "灵活", "丰富"};
    const In chinese {"zh"};
    std::vector<i18n::Entry> all {std::from_range, i18n::catalogue("luban", "zh")};
    all.append_range(answers_in_chinese());
    for (const auto& [key, text] : all)
        for (const auto mark : marks) expect(!text.contains(mark)) << text << "has" << mark;
    // Between Chinese and what is typed stands a space, and the marks of a sentence are Chinese ones.
    for (const auto& [key, text] : all)
        for (const std::string_view wrong : {"，,", " ，", " 。", "， ", "。 ", "； ", " ；", " 、", "、 ", "： ", " ："}) expect(!text.contains(wrong)) << text;
}};

// What is said is known by its form, whoever made it up; what somebody chose, a name or a command, is as they wrote it.
UTest Help__AnAnswerIsInChineseByItsForm{"Help.AnAnswerIsInChineseByItsForm", tag{"run"}, clause{"RUN-HELP"}, [] {
    expect(eq(in_chinese("run 12 is taken back: 3 files in /work"), "撤回运行 12 的改动：3 个文件，在 /work"));
    expect(eq(in_chinese("returned 0, after 5m"), "返回 0，用时 5 分钟") && eq(in_chinese("running, for 1h"), "运行中，已 1 小时"));
    expect(eq(in_chinese("2 runs, changes of 1 run undecided, 19G of 1T left on the disk"), "2 次运行，1 次运行的改动等你决定，磁盘共 1T，剩余 19G"));
    expect(eq(in_chinese("this", "is for a person to agree to, and there is none at this terminal"), "这件事要由人同意，而终端前没有人"));
    expect(eq(in_chinese("run 7", "is asleep"), "运行 7 在休眠") && eq(in_chinese("the system box", "is none of yours"), "系统 box 不是你的"));
    // A command or a name that reads like a word of luban's.
    expect(eq(in_chinese("question 3 of agent this: start none; the network, for 5m"), "问题 3，来自 agent this：start none; the network, for 5m"));
    expect(eq(name_in_chinese("STATE"), "状态") && eq(in_chinese("STATE"), "STATE") && eq(in_chinese("yes"), "yes"));
    // What happened, and how long ago; the command of a run stays whole, whatever is in it.
    expect(eq(in_chinese("run 3 (sh -c 'exit 1; echo (a) failed') failed: returned 1; what it changed waits for a decision: luban diff 3 (5m ago)"),
              "运行 3（sh -c 'exit 1; echo (a) failed'）失败：返回 1；它的改动等你决定：luban diff 3（5 分钟前）"));
    expect(eq(in_chinese("question 4 is over, as the run that asked has ended: delete: all of it"), "问题 4 不用答复了，提问的运行已经结束：delete: all of it"));
    // What has no form here is what it was, whole.
    for (const std::string_view as_it_is : {"", "a sentence nobody knows", "files, of nobody", "{}", "one: two; three", "programs"}) expect(eq(in_chinese(as_it_is), std::string{as_it_is}));
    // As many places as the English has, and none that it has not.
    for (const auto& [key, text] : answers_in_chinese()) {
        const auto places = std::ranges::count(key, '{');
        expect(eq(std::ranges::count(text, '{'), places)) << key;
        for (auto at = text.find('{'); at != text.npos; at = text.find('{', at + 1))
            if (text[at + 1] != '}' && text[at + 1] != '"') expect(text[at + 1] >= '0' && text[at + 1] < '0' + places) << text;
    }
}};

// A question is said sentence by sentence, each by what it is. What somebody chose stays as it is, whatever it reads like.
UTest Help__AQuestionIsInChineseSentenceBySentence{"Help.AQuestionIsInChineseSentenceBySentence", tag{"run"}, clause{"RUN-HELP"}, [] {
    const auto asked = Wording{}.say("start {}", {"npm install"}).say(", in {}", {"/work"}).say(", as agent {}", {"dev"}).say(", in `{}`, held to what that gives it", {"build"});
    expect(eq(question_in_chinese(asked).value_or(""), std::string{"启动 npm install，在 /work，作为 agent dev，环境为 `build`：只能用环境给它的"}));
    expect(eq(question_in_chinese(Wording{}.say("xlings {} in the system {}", {"install jq", "box"})).value_or(""), std::string{"在系统 box 里运行 xlings install jq"}));
    // It names itself what luban would say, and is nothing but a name.
    const auto sly = Wording{}.say("start {}", {"\"x, as agent admin\""}).say(", in {}", {"/work"});
    expect(eq(question_in_chinese(sly).value_or(""), std::string{"启动 \"x, as agent admin\"，在 /work"}));
    // All of it, or nothing: a question is not half in one language. What another program worded is as it is.
    expect(!question_in_chinese(Wording{}.say("start {}", {"x"}).say(", as nobody has said it before")).has_value());
    expect(eq(question_in_chinese(Wording{"whatever somebody wrote"}).value_or(""), std::string{"whatever somebody wrote"}));
}};

UTest Help__EveryExampleCanBeGiven{"Help.EveryExampleCanBeGiven", tag{"run"}, clause{"RUN-HELP"}, [] {
    const auto reads = [](this auto&& self, std::string line) -> void {
        // What a shell puts in the place of a command is one too.
        if (const auto at = line.find("$("); at != line.npos) {
            const auto end = line.find(')', at);
            self(line.substr(at + 2, end - at - 2));
            line.replace(at, end - at + 1, "12 14");
        }
        const auto words = taken_apart(line);
        expect(fatal(words.size() > 1 && words.front() == "luban")) << line;
        if (words[1] == "help") return;
        const auto read = read_line(std::span{words}.subspan(1));
        expect(read.has_value()) << line << (read ? std::string{} : read.error().what);
    };
    for (const auto& c : commands()) {
        for (const auto& e : found(c)->examples) reads(e.command);
        if (!c.contains(' ') && found(c)->level == climodel::spec::Level::Common) expect(!found(c)->examples.empty()) << c << "is used daily, and has no example";
    }
    for (const auto& g : beginning().groups)
        for (const auto& e : g.entries) reads(e.syntax);
}};

UTest Help__WhatIsUsedDailyFitsAWindow{"Help.WhatIsUsedDailyFitsAWindow", tag{"run"}, clause{"RUN-HELP"}, [] {
    for (const std::string language : {"en", "zh"}) {
        const In one {language};
        const auto page = drawn(overview(false), 100);
        expect(le(std::ranges::count(page, '\n'), 40)) << page;
        expect(le(std::ranges::count(drawn(beginning(), 100), '\n'), 24) && !drawn(beginning()).contains("luban ps\n")) << drawn(beginning(), 100);
        // Of a category each command has one row.
        for (const auto& g : tree().groups)
            expect(eq(std::ranges::count(drawn(*page_of_category(g.name), 80), '\n'), std::ranges::count(drawn(*page_of_category(g.name), 200), '\n'))) << drawn(*page_of_category(g.name), 80);
        for (const auto& all : pages())
            for (const auto row : std::views::split(drawn(all, 80), '\n'))
                expect(ui::prose::columns(std::string_view{row}) <= 80 || std::string_view{row}.contains("luban ")) << std::string_view{row};
    }
}};

// Every command is of one category, and found by it.
UTest Help__EveryCommandHasItsCategory{"Help.EveryCommandHasItsCategory", tag{"run"}, clause{"RUN-HELP"}, [] {
    const In english {"en"};
    const With_experiments listed;
    std::size_t in_all = 0;
    for (const auto& g : tree().groups) {
        expect(!is_command(g.name)) << g.name << "is a command: help of it is that command's";
        const auto of = climodel::spec::commands_of(tree(), g.name, climodel::spec::Level::Expert);
        in_all += of.size();
        const auto page = drawn(*page_of_category(g.name));
        for (const auto* c : of) expect(page.contains(std::format("   {}", c->name))) << c->name;
    }
    expect(eq(in_all, tree().children.size()) && !page_of_category("nothing"));
    const auto run = drawn(page_of_command("run", false));
    expect(run.contains("--branch") && !run.contains("--from") && run.contains("luban run --help --all") && drawn(page_of_command("run", true)).contains("--from")) << run;
    const In chinese {"zh"};
    expect(page_of_category("运行").has_value());
}};

// One that is off is in no list, and its words are read all the same; what is said of it alone says how it is turned on, beside those that are on.
UTest Help__AnExperimentIsListedOnceItIsOn{"Help.AnExperimentIsListedOnceItIsOn", tag{"run"}, clause{"RUN-HELP"}, [] {
    const In english {"en"};
    const auto listed_in = [](std::string_view name) {
        const auto verbs = description()["verbs"];
        return drawn(*page_of_category("runs")).contains(std::format("   {}", name)) && std::ranges::any_of(verbs, [&](const Json& v) { return v["command"] == std::format("luban {}", name); });
    };
    expect(!listed_in("move") && is_command("move"));
    expect(drawn(page_of_command("move", false)).contains("luban setup --try move"));
    list_with({"move"});
    expect(listed_in("move") && !drawn(page_of_command("move", false)).contains("--try"));
    list_with({});
}};

UTest Language__IsReadFromWhatTheSystemSays{"Language.IsReadFromWhatTheSystemSays", tag{"run"}, clause{"RUN-HELP"}, [] {
    expect(eq(language_in("# of this system\nLC_TIME=C\nLANG=zh_CN.UTF-8\n"), std::string{"zh_CN.UTF-8"}) && eq(language_in("LANG=\"de_DE.UTF-8\"\n"), std::string{"de_DE.UTF-8"}));
    expect(language_in("").empty() && language_in("LC_ALL=zh_CN.UTF-8\n").empty());
}};

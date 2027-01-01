// luban.cli.help: the commands as a person reads them, at three depths: the categories with what is used daily, one category whole, one
// command. All of it comes from the tree (luban.cli.command_tree), in the person's language (luban.cli.language).
export module luban.cli.help;

import std;
import mcpplibs.cliui.help;
export import luban.cli.command_tree;

export namespace luban {

using Page = mcpplibs::cliui::help::Page;

Page overview(bool whole);
// By its name, or its heading in the person's language. `whole`: with what each command does to the world.
std::optional<Page> page_of_category(std::string_view name, bool whole = false);
Page                page_of_command(std::string_view words, bool whole);
// What `luban` alone says: what there is now and waits for somebody, and what it is for, both in the words that deal with it.
struct Now {
    std::size_t                runs { 0 }, questions { 0 }, notices { 0 };
    std::vector<std::uint64_t> undecided {};    // runs whose changes wait
};
Page beginning(const Now& now = {});

}  // namespace luban

module :private;

import luban.home.version;
import luban.i18n;

namespace luban {

namespace {

namespace spec = luban::climodel::spec;
using i18n::tr;
using i18n::trf;
using spec::Level;
using Entry = mcpplibs::cliui::help::Entry;
using Group = mcpplibs::cliui::help::Group;

std::string in_theirs(std::string_view text) { return std::string{tr(text)}; }

// Of a command, its words with those it takes: `take <run>`.
std::string shape(const spec::CommandSpec& c, std::string_view words) {
    std::string out {words};
    for (const auto& a : c.arguments) out += std::format(" {}{}{}{}", a.required ? '<' : '[', a.name, a.required ? '>' : ']', a.variadic ? "..." : "");
    return out;
}

std::string tag(const spec::CommandSpec& c) { return in_theirs(std::format("luban.effect.{}", c.effect)); }

// What a command is for, without what goes with that: a list has the first, and what is said of the command alone has both.
std::string in_brief(std::string text) {
    for (const std::string_view then : {"; ", "；"})    // that of English, and of Chinese
        if (const auto at = text.find(then); at != text.npos) text.resize(at);
    return text;
}

// Of a list. `whole`: with all that is said of it, and what it does to the world.
Entry entry(const spec::CommandSpec& c, std::string syntax, bool whole) {
    auto says = in_theirs(c.description);
    return {std::move(syntax), whole ? std::move(says) : in_brief(std::move(says)), whole ? tag(c) : std::string{}};
}

constexpr std::size_t kExamples = 4;    // of a category

std::string names_of_categories() { return tree().groups | std::views::transform(&spec::GroupSpec::name) | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>(); }

std::vector<mcpplibs::cliui::Command> examples(std::span<const spec::Example> those) {
    return those | std::views::transform([](const auto& e) { return mcpplibs::cliui::Command{e.command, in_theirs(e.purpose)}; }) | std::ranges::to<std::vector>();
}

}  // namespace

Page overview(bool whole) {
    Page page {.title = "Luban OS", .version = std::string{kVersion}, .about = in_theirs(tree().description), .beside = !whole};
    for (const auto& g : tree().groups) {
        Group group {in_theirs(g.heading), {}};
        for (const auto* c : spec::commands_of(listed(), g.name, whole ? Level::Expert : Level::Common)) group.entries.push_back(entry(*c, whole ? c->name : shape(*c, c->name), whole));
        page.groups.push_back(std::move(group));
    }
    page.next = {{"luban <command> --help", in_theirs("one command, with examples")}, {"luban help <category>", names_of_categories()}};
    if (!whole) page.next.push_back({"luban help --all", in_theirs("every command, and what it does to the world")});
    page.next.push_back({"luban help --json", in_theirs("the same for a program")});
    return page;
}

std::optional<Page> page_of_category(std::string_view name, bool whole) {
    const auto of = std::ranges::find_if(tree().groups, [&](const auto& g) { return g.name == name || tr(g.heading) == name; });
    if (of == tree().groups.end()) return std::nullopt;
    Page  page {.title = in_theirs(of->heading), .about = in_theirs(of->description)};
    Group all, tried {in_theirs("Examples"), {}};
    std::set<std::string_view> effects;
    const auto add = [&](const spec::CommandSpec& c, std::string_view words) {
        all.entries.push_back(entry(c, std::string{words}, whole));
        effects.insert(c.effect);
    };
    for (const auto* c : spec::commands_of(listed(), of->name, Level::Expert)) {
        add(*c, c->name);
        for (const auto& child : c->children) add(child, std::format("{} {}", c->name, child.name));
        // One of each that is used daily: the others are with the command.
        if (c->level == Level::Common && !c->examples.empty() && tried.entries.size() < kExamples) tried.entries.push_back({c->examples.front().command, in_theirs(c->examples.front().purpose), {}});
    }
    page.groups.push_back(std::move(all));
    page.next = {{"luban <command> --help", in_theirs("one command, with examples")}};
    if (!whole) {
        page.groups.push_back(std::move(tried));
        page.next.push_back({std::format("luban help {} --all", of->name), in_theirs("the same, and what each does to the world")});
        return page;
    }
    Group meaning {in_theirs("What a command does to the world"), {}};
    for (const auto effect : {"read", "reversible", "irreversible", "external"})
        if (effects.contains(effect)) meaning.entries.push_back({in_theirs(std::format("luban.effect.{}", effect)), in_theirs(std::format("luban.effect.{}.is", effect)), {}});
    page.groups.push_back(std::move(meaning));
    return page;
}

Page page_of_command(std::string_view words, bool whole) {
    const auto& c = *found(words);
    Page page {.title = std::format("luban {}", words), .about = std::format("{}\n{}", tr(c.description), tr(std::format("luban.effect.{}.is", c.effect))), .usage_heading = in_theirs("Usage"),
               .usage = {std::format("luban {}{}", words, c.options.empty() ? "" : " [options]") + shape(c, "")}, .examples_heading = in_theirs("Examples"), .examples = examples(c.examples)};
    if (!c.arguments.empty()) {
        Group arguments {in_theirs("Words"), {}};
        for (const auto& a : c.arguments) arguments.entries.push_back({std::format("<{}>", a.name), in_theirs(a.description), {}});
        page.groups.push_back(std::move(arguments));
    }
    if (!c.children.empty()) {
        Group children {in_theirs("Commands of its own"), {}};
        for (const auto& child : c.children) children.entries.push_back(entry(child, std::format("{} {}", words, child.name), whole));
        page.groups.push_back(std::move(children));
    }
    if (const auto turns = turned_on_by(words)) page.next.push_back({*turns, in_theirs("an experiment, which is off: this turns it on")});
    // In the order they are declared, those of one heading together; those without one are first.
    std::size_t held = 0;
    for (const auto& o : c.options) {
        if (o.level != Level::Common && !whole) {
            ++held;
            continue;
        }
        const auto heading = in_theirs(o.group.empty() ? "Options" : o.group);
        auto       group   = std::ranges::find(page.options, heading, &Group::heading);
        if (group == page.options.end()) group = page.options.insert(o.group.empty() ? page.options.begin() : page.options.end(), Group{heading, {}});
        group->entries.push_back({o.syntax, in_theirs(o.description), {}});
    }
    if (held != 0) page.next.push_back({std::format("luban {} --help --all", words), trf("options that are needed seldom: {}", held)});
    if (const auto above = words.find(' '); above != words.npos) page.next.push_back({std::format("luban {} --help", words.substr(0, above)), in_theirs("the others of its kind")});
    else page.next.push_back({std::format("luban help {}", c.group), in_theirs("the others of its category")});
    return page;
}

Page beginning(const Now& now) {
    Page page {.title = "Luban OS", .version = std::string{kVersion}, .about = in_theirs(tree().description)};
    const auto commands = [](std::string_view heading, std::initializer_list<std::pair<std::string_view, std::string_view>> those) {
        Group out {in_theirs(heading), {}};
        for (const auto& [command, purpose] : those) out.entries.push_back({std::string{command}, in_theirs(purpose), {}});
        return out;
    };
    page.groups = {commands("In a project", {{"luban run --branch -- make test", "the project stays as it is"}, {"luban run --in confined -- ./script.sh", "it finds nothing but the project"}, {"luban ps --all", "what runs, and what has ended"}}),
                   commands("With an agent", {{"luban run omp", "an agent, on a branch"}, {"luban may", "what waits for your answer"}, {"luban admin", "who looks after this system"}}),
                   commands("A system of your own", {{"luban new box", "a Linux with its own packages"}, {"luban enter box", "its shell"}})};
    Group waits {in_theirs("Now"), {}};
    if (now.questions != 0) waits.entries.push_back({"luban may", trf("questions that wait for your answer: {}", now.questions), {}});
    for (const auto run : now.undecided | std::views::take(3)) waits.entries.push_back({std::format("luban diff {}", run), trf("what run {} changed waits to be taken", run), {}});
    if (now.runs != 0) waits.entries.push_back({"luban ps", trf("runs that go on: {}", now.runs), {}});
    if (now.notices != 0) waits.entries.push_back({"luban notices", trf("notices you have not seen: {}", now.notices), {}});
    if (!waits.entries.empty()) page.groups.insert(page.groups.begin(), std::move(waits));
    page.next = {{"luban help", in_theirs("the commands, by category")}, {"luban setup --check", in_theirs("what this system can do")}};
    return page;
}

}  // namespace luban

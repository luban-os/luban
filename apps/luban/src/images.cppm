// luban.cli.images: a system carried elsewhere and back, and written to a drive. The files and the drives these name are the person's, so
// they are done where the person is, and never asked for from inside a run.
export module luban.cli.images;

import std;
export import luban.cli.command_tree;

export namespace luban {

// The status of the command; nothing where it is none of these.
std::optional<int> of_the_images(const Typed& t);

}  // namespace luban

module :private;

import luban.image;
import luban.cli.output;
import luban.cli.telling;
import luban.ipc.client;
import mcpplibs.os.interrupt;

namespace luban {

namespace {

namespace os = mcpplibs::os;
namespace fs = std::filesystem;

class Command {
public:
    Command(const Typed& t, Home home) : t_(t), home_(std::move(home)), systems_(home_, std::ref(telling_), os::interrupt::token()) {}

    int run() {
        if (t_.command == "export") return carry_out();
        return bring_in();
    }

private:
    int no(std::string_view what, const Problems& why) const { return refuse(what, why, t_.json()); }

    int carry_out() {
        const auto& name = t_.words[0];
        const auto& said = t_.words[1];
        std::error_code none;
        // `box/` is a directory, whether it is there or not.
        const auto to = fs::absolute(said, none).lexically_normal();
        const auto at = plain(to.string());
        if (fs::exists(fs::symlink_status(to, none))) return no("nothing was written", {{at, "is there, and stays as it is", {}}});
        if (!fs::is_directory(to.parent_path(), none)) return no("nothing was written", {{plain(to.parent_path().string()), "is no directory", {}}});
        // Whoever finds the file finds all of it.
        const fs::path partial {to.string() + ".partial"};
        // Its accounts and the files of its users are in it: it is the person's alone, until they say otherwise.
        if (const auto done = write_file(partial, "").and_then([&] { return permit({partial}, "600"); }); !done) return no("nothing was written", {{at, done.error(), {}}});
        const auto written = write_portable(systems_, name, partial, std::ref(telling_), os::interrupt::token());
        if (!written) {
            fs::remove(partial, none);
            return no("nothing was written", written.error());
        }
        fs::rename(partial, to, none);
        if (none) return no("nothing was written", {{at, none.message(), {}}});
        const auto size = fs::file_size(to, none);
        const Steps next {{"make it there", {"luban", "import", to.filename().string()}}};
        if (t_.json()) return give(Json{{"system", name}, {"file", at}, {"bytes", size}, {"files", written->files}}, next);
        std::println("{} is in {}: {}, {}", name, at, count(written->files, "file"), bytes(size));
        for (const auto& step : next) std::println("  {}: {}", step.why, line_of(step));
        return 0;
    }

    int bring_in() {
        std::error_code none;
        const auto file = fs::absolute(t_.words.front(), none).lexically_normal();
        const auto what = read_portable(file, os::interrupt::token());
        if (!what) return no("nothing was made", what.error());
        const auto name = t_.value("--name").value_or(what->name);
        if (const auto can = Systems::can_be_called(name); !can) return no("nothing was made", {can.error()});
        if (System::there(systems_.xlings().directory(), name)) return no("nothing was made", {{std::format("the system {}", name), "is there already", "--name <another>"}});
        // Its programs are whatever the file says: nothing else vouches for them.
        if (!t_.has("--yes")) {
            if (t_.json()) return no("nothing was made", {{plain(file.string()), "carries programs from elsewhere, and is to be agreed to", "--yes"}});
            table({{"system", name}, {"made from", std::format("{} ({})", what->lineage.title(), what->lineage.layers.front().ref)}, {"holds", std::format("{}, {}", count(what->files, "file"), bytes(fs::file_size(file, none)))},
                   {"packages", std::format("{}: {}", what->packages.size(), what->packages | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>())}});
            const auto yes = agreed_here("Its programs are as this file has them. Take it, where you trust whoever gave it to you?");
            if (!yes) return no("nothing was made", {{plain(file.string()), "carries programs from elsewhere, and there is nobody at this terminal to agree to them", "--yes"}});
            if (!*yes) return kNo;
        }
        fs::create_directories(home_.systems(), none);
        const auto made = make_from(systems_, *what, file, name, home_.systems(), [this](const std::string& system) { return tried(home_, system); }, std::ref(telling_), os::interrupt::token());
        if (!made) return no("nothing was made", made.error());
        // How its runs were held, where that was settled beside it and nobody has written it here.
        const auto before = read_settled(what->settings, what->policy);
        const auto how    = definition_file(home_, name);
        if (before.any() && !fs::exists(how, none)) {
            fs::create_directories(how.parent_path(), none);
            if (const auto done = write_file(how, as_definition(name, before)); !done) return no(std::format("{} is made, and how its runs are is not written", name), {{plain(how.string()), done.error(), {}}});
        }
        Steps next;
        if (!made->shell.empty()) next.push_back({"go into it", {"luban", "enter", name}});
        if (t_.json()) return give(to_json(*made), next);
        std::println("{}  {}, {}, generation {}", made->name, made->title, count(made->packages.size(), "package"), made->generation);
        for (const auto& step : next) std::println("  {}: {}", step.why, line_of(step));
        return 0;
    }

    const Typed& t_;
    Home         home_;
    Telling      telling_ {t_.json()};
    Systems      systems_;
};

}  // namespace

std::optional<int> of_the_images(const Typed& t) {
    constexpr std::string_view those[] = {"system.export", "system.import", "system.write"};
    if (!std::ranges::contains(those, t.verb())) return std::nullopt;
    if (Outside::of_this_run()) return refuse("nothing was done", {{std::format("luban {}", t.command), "names files of your owner's computer, and is not done for a run", "your owner gives it, outside of every run"}}, t.json());
    const auto home = Home::of_this_person();
    if (!home) return refuse("nothing was done", {{"luban's directory", home.error(), {}}}, t.json());
    return Command{t, *home}.run();
}

}  // namespace luban

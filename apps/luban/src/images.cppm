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
        const auto  form = form_of(said);
        std::error_code none;
        const auto absolute = fs::absolute(said, none).lexically_normal();
        const auto to = absolute.has_filename() ? absolute : absolute.parent_path();
        const auto at = plain(to.string());
        const auto refused = [&](std::string where, std::string what, std::string help = {}) { return no("nothing was written", {{std::move(where), std::move(what), std::move(help)}}); };
        if (!form) return refused(at, "does not say what it is to be", ".luban for another luban; .tar, .tar.gz, .tar.xz, .tar.zst or a directory/ for others; .img, .qcow2, .iso or .ext4 to start a computer from");
        Medium medium {.to = to, .form = *form, .kernel = {}, .size = 0};
        if (const auto kernel = t_.value("--kernel")) {
            if (!starts(*form) || *form == Form::files) return refused("--kernel", "is for .img, .qcow2 and .iso, which a computer starts from");
            medium.kernel = fs::absolute(*kernel, none);
        }
        if (const auto size = t_.value("--size")) {
            const auto bytes = bytes_said(*size);
            if (!bytes || !starts(*form) || *form == Form::disc) return refused("--size", bytes ? "is for .img, .qcow2 and .ext4, whose files can become more" : "is a size as in 8G");
            medium.size = *bytes;
        }
        if (fs::exists(fs::symlink_status(to, none))) return refused(at, "is there, and stays as it is");
        if (!fs::is_directory(to.parent_path(), none)) return refused(plain(to.parent_path().string()), "is no directory");
        const auto written = *form == Form::portable ? carried_whole(name, to) : made_plain(name, medium);
        if (!written) return no("nothing was written", written.error());

        const auto  file = to.filename().string();
        const bool  directory = *form == Form::directory;
        const auto  size = directory ? 0 : fs::file_size(to, none);
        Steps next;
        if (*form == Form::portable) next.push_back({"make it there", {"luban", "import", file}});
        if (*form == Form::tar || *form == Form::tar_gz) next.append_range(Steps{{"in docker", {"docker", "import", file, name}}, {"on Windows", {"wsl", "--import", name, name, file}}});
        if (*form == Form::disk || *form == Form::disc) next.push_back({"onto a drive", {"luban", "write", file, "<device>"}});
        if (t_.json()) return give(Json{{"system", name}, {"file", at}, {"bytes", size}, {"files", *written}}, next);
        std::println("{} is in {}: {}{}", name, at, count(*written, "file"), directory ? "" : ", " + bytes(size));
        for (const auto& step : next) std::println("  {}: {}", step.why, line_of(step));
        return 0;
    }

    std::expected<std::size_t, Problems> carried_whole(const std::string& name, const fs::path& to) const {
        std::error_code none;
        const auto      not_done = [&](std::string why) { return std::unexpected(Problems{{plain(to.string()), std::move(why), {}}}); };
        // Whoever finds the file finds all of it. The accounts and the files of its users are in it: it is the person's alone, until they
        // say otherwise.
        const fs::path partial {to.string() + ".partial"};
        if (const auto done = write_file(partial, "").and_then([&] { return permit({partial}, "600"); }); !done) return not_done(done.error());
        const auto written = write_portable(systems_, name, partial, std::ref(telling_), os::interrupt::token());
        if (written) fs::rename(partial, to, none);
        const auto why = none.message();
        const bool put = written && !none;
        if (!put) fs::remove(partial, none);
        if (!written) return std::unexpected(written.error());
        return put ? std::expected<std::size_t, Problems>{written->files} : not_done(why);
    }

    std::expected<std::size_t, Problems> made_plain(const std::string& name, const Medium& medium) const {
        const auto system = System::named(systems_.xlings().directory(), name);
        if (!system) return std::unexpected(Problems{system.error()});
        return write_medium(*system, medium, Finding{{}, home_.person_home}, std::ref(telling_), os::interrupt::token());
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
    mutable Telling telling_ {t_.json()};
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

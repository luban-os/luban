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
import luban.cli.became;
import luban.cli.output;
import luban.cli.shared_linux;
import luban.cli.systems;
import luban.cli.telling;
import luban.ipc.client;
import mcpplibs.os.fs;
import mcpplibs.os.interrupt;

namespace luban {

namespace {

namespace os = mcpplibs::os;
namespace fs = std::filesystem;

class Command {
public:
    Command(const Typed& t, Home home) : t_(t), home_(std::move(home)), systems_(home_, std::ref(telling_), os::interrupt::token()) {}

    int run() {
        const int status = t_.command == "export" ? carry_out() : t_.command == "import" ? bring_in() : onto_a_drive();
        return told(home_, done_, status);
    }

private:
    int no(std::string_view what, const Problems& why) const { return refuse(what, why, t_.json()); }

    int carry_out() {
        const auto& name = t_.words[0];
        const auto& said = t_.words[1];
        const auto* const way = way_of(said);
        std::error_code none;
        const auto absolute = fs::absolute(said, none).lexically_normal();
        const auto to = absolute.has_filename() ? absolute : absolute.parent_path();
        // The path of a person outside is not known here.
        const auto at = for_a_person_outside() ? to.filename().string() : plain(to.string());
        const auto refused = [&](std::string where, std::string what, std::string help = {}) { return no("nothing was written", {{std::move(where), std::move(what), std::move(help)}}); };
        if (!way) return refused(at, "does not say what it is to be", kinds());
        const auto medium = asked_for(to, *way);
        if (!medium) return no("nothing was written", medium.error());
        if (fs::exists(fs::symlink_status(to, none))) return refused(at, "is there, and stays as it is");
        if (!fs::is_directory(to.parent_path(), none)) return refused(plain(to.parent_path().string()), "is no directory");
        if (const auto still = ready_to_be_read(name); !still) return no("nothing was written", still.error());
        const auto written = way->form == Form::portable ? carried_whole(name, to) : made_plain(name, *medium);
        if (!written) return no("nothing was written", written.error());

        const auto  file = to.filename().string();
        const bool  directory = way->form == Form::directory;
        const auto  size = directory ? 0 : fs::file_size(to, none);
        Steps next;
        if (way->form == Form::portable) next.push_back({"make it there", {"luban", "import", file}});
        if (way->form == Form::tar || way->form == Form::tar_gz) next.append_range(Steps{{"in docker", {"docker", "import", file, name}}, {"on Windows", {"wsl", "--import", name, name, file}}});
        if (way->drive) next.push_back({"onto a drive", {"luban", "write", file, "<device>"}});
        if (t_.json()) return give(Json{{"system", name}, {"file", at}, {"bytes", size}, {"files", *written}}, next);
        did("{} is in {}: {}{}", name, at, count(*written, "file"), directory ? "" : ", " + bytes(size));
        go_on(next);
        return 0;
    }

    // What a file can be, by its ending, for a person.
    static std::string kinds() {
        return std::format("{} {}; {} {}; {} {}", endings([](const Way& w) { return w.use == kForLuban; }), kForLuban, endings([](const Way& w) { return w.use == kForOthers; }), kForOthers,
                           endings([](const Way& w) { return w.use == kToStart; }), kToStart);
    }

    std::expected<Medium, Problems> asked_for(const fs::path& to, const Way& way) const {
        const auto refused = [](std::string where, std::string what) { return std::unexpected(Problems{{std::move(where), std::move(what), {}}}); };
        Medium     out {.to = to, .way = &way, .kernel = {}, .size = 0};
        // The directory is one of this computer's: a file system is made on the Linux's own disk.
        if (for_a_person_outside()) out.room = home_.systems(), out.called = to.filename().string();
        if (const auto kernel = t_.value("--kernel")) {
            std::error_code none;
            if (!way.kernel) return refused("--kernel", std::format("is for {}, which a computer starts from", endings([](const Way& w) { return w.kernel; })));
            out.kernel = fs::absolute(*kernel, none);
        }
        if (const auto size = t_.value("--size")) {
            const auto bytes = bytes_said(*size);
            if (!bytes || !way.grows) return refused("--size", bytes ? std::format("is for {}, whose files can become more", endings([](const Way& w) { return w.grows; })) : "is a size as in 8G");
            out.size = *bytes;
        }
        return out;
    }

    // One that was not finished is not whole. And a system's files are read one after another: what runs there could put another thing at
    // a name between looking at it and reading it.
    std::expected<void, Problems> ready_to_be_read(const std::string& name) const {
        if (not_finished(home_.systems(), name)) return std::unexpected(Problems{unfinished(name)});
        const auto runs = runs_in(name);
        if (!runs) return std::unexpected(runs.error());
        if (runs->empty()) return {};
        return std::unexpected(Problems{{std::format("run {}", *runs | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>()), std::format("is at work in {}", name), std::format("luban stop {}", name)}});
    }

    std::expected<std::size_t, Problems> carried_whole(const std::string& name, const fs::path& to) const {
        const auto not_done = [](const fs::path& where, std::string why, std::string help = {}) {
            return std::unexpected(Problems{{for_a_person_outside() ? where.filename().string() : plain(where.string()), std::move(why), std::move(help)}});
        };
        // Whoever finds the file finds all of it. It is written beside, made anew: what was there is not this one's to write over or to
        // remove, and of two that write one file the second finds the first's.
        const fs::path partial {to.string() + ".partial"};
        if (const auto made = os::fs::publish(partial, ""); !made)
            return made.error().code == os::errc::exists ? not_done(partial, "is there: another is writing it, or was ended while it did", "remove it, where nobody is writing it") : not_done(partial, made.error().message());
        struct Unfinished {
            fs::path at;
            ~Unfinished() {
                std::error_code none;
                if (!at.empty()) fs::remove(at, none);
            }
        } unfinished {partial};
        // The accounts and the files of its users are in it: it is the person's alone, until they say otherwise.
        if (const auto done = permit({partial}, "600"); !done) return not_done(partial, done.error());
        const auto written = write_portable(systems_, name, partial, std::ref(telling_), os::interrupt::token());
        if (!written) return std::unexpected(written.error());
        if (const auto put = put_in_place(partial, to); !put) return not_done(to, put.error());
        unfinished.at.clear();
        return written->files;
    }

    std::expected<std::size_t, Problems> made_plain(const std::string& name, const Medium& medium) const {
        const auto system = System::named(systems_.xlings().directory(), name);
        if (!system) return std::unexpected(Problems{system.error()});
        return write_medium(*system, medium, Finding{{}, home_.person_home}, std::ref(telling_), os::interrupt::token());
    }

    int bring_in() {
        if (const auto can = Systems::can_be_made(); !can) return no("nothing was made", {can.error()});
        std::error_code none;
        const auto file = fs::absolute(t_.words.front(), none).lexically_normal();
        const auto what = read_portable(file, os::interrupt::token());
        if (!what) return no("nothing was made", what.error());
        const auto name = t_.value("--name").value_or(what->name);
        if (const auto can = Systems::can_be_called(name); !can) return no("nothing was made", {can.error()});
        if (not_finished(home_.systems(), name)) return no("nothing was made", {unfinished(name)});
        if (System::there(systems_.xlings().directory(), name)) return no("nothing was made", {{std::format("the system {}", name), "is there already", "--name <another>"}});
        // Its programs are whatever the file says: nothing else vouches for them. Those that are not here yet go where all systems have
        // theirs, and are then used by the systems made later.
        if (!t_.has("--yes")) {
            const auto fresh = systems_.not_here(what->payloads).size();
            const auto more  = fresh == 0 ? std::string{} : std::format(": {} of it {} not here yet, and {} then used by the systems you make later", count(fresh, "package"), fresh == 1 ? "is" : "are", fresh == 1 ? "is" : "are");
            if (t_.json()) return no("nothing was made", {{plain(file.string()), "carries programs from elsewhere" + more + "; it is to be agreed to", "--yes"}});
            std::vector<std::vector<std::string>> rows {{"system", name}, {"made from", std::format("{} ({})", what->lineage.title(), what->lineage.layers.front().ref)}, {"holds", std::format("{}, {}", count(what->files, "file"), bytes(fs::file_size(file, none)))},
                                                        {"packages", std::format("{}: {}", what->packages.size(), what->packages | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>())}};
            if (fresh != 0) rows.push_back({"new here", std::format("{} with what they need, {} of them {} not here yet: later systems use {}", count(what->payloads.size(), "package"), fresh, fresh == 1 ? "is" : "are", fresh == 1 ? "it" : "them")});
            facts(rows);
            const auto yes = agreed_here("Its programs are as this file has them. Take it, where you trust whoever gave it to you?");
            if (!yes) return no("nothing was made", {{plain(file.string()), "carries programs from elsewhere, and there is nobody at this terminal to agree to them", "--yes"}});
            if (!*yes) return not_agreed();
        }
        fs::create_directories(home_.systems(), none);
        const auto made = make_from(systems_, *what, file, name, home_.systems(), [this](const std::string& system) { return tried(home_, system); }, std::ref(telling_), os::interrupt::token());
        done_ = {t_.command, name, made ? Became::made : Became::failed, made ? Problems{} : made.error()};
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
        did("{}  {}, {}, generation {}", made->name, made->title, count(made->packages.size(), "package"), made->generation);
        go_on(next);
        return 0;
    }

    // ── a drive ───────────────────────────────────────────────────────

    // Whether the person means that drive, whose content nobody has again: they write its name, or say its serial number beforehand.
    std::expected<bool, Problems> meant(const Drive& drive, const std::string& loses) const {
        const auto given = t_.value("--serial");
        if (given)
            if (const auto not_it = not_by_serial(drive, *given)) return std::unexpected(Problems{*not_it});
        if (t_.has("--yes") && given) return true;
        const auto say_it = drive.serial.empty() ? std::format("at a terminal, without --yes: luban write {} {}", t_.words[0], t_.words[1])
                                                 : std::format("luban write {} {} --yes --serial {}", t_.words[0], t_.words[1], drive.serial);
        if (t_.has("--yes") || t_.json()) return std::unexpected(Problems{{drive.device, loses + ", and --yes alone does not say that this drive is meant", say_it}});
        tell("{} {}.", drive.device, loses);
        const auto answer = asked_here(std::format("Its name ({}), to go on:", drive.name));
        if (!answer) return std::unexpected(Problems{{drive.device, loses + ", and there is nobody at this terminal to agree to it", say_it}});
        return *answer == drive.name;
    }

    int onto_a_drive() {
        const auto  refused = [&](const Problems& why) { return no("nothing was written", why); };
        const auto& source  = t_.words[0];
        const auto  drive   = drive_at(t_.words[1]);
        if (!drive) return refused({drive.error()});
        std::error_code none;
        const auto file  = fs::absolute(source, none).lexically_normal();
        const bool image = fs::is_regular_file(file, none);
        const auto way   = image ? way_of(source) : nullptr;
        if (image && !(way && way->drive)) return refused({{plain(file.string()), "is not written to a drive as it is", "luban export <system> <name>.img"}});
        if (!image && !System::there(systems_.xlings().directory(), source)) return refused({{source, "is no file and none of your systems", "luban ls"}});
        if (!image)
            if (const auto still = ready_to_be_read(source); !still) return refused(still.error());
        for (const auto* of_a_system : {"--kernel", "--size"})
            if (image && t_.has(of_a_system)) return refused({{of_a_system, std::format("is for a system, and {} is an image already", source), {}}});
        const auto larger = [&](std::uint64_t size) { return Problems{{drive->device, std::format("has {}, and {} is {}", bytes(drive->bytes), source, bytes(size)), {}}}; };
        if (image && fs::file_size(file, none) > drive->bytes) return refused(larger(fs::file_size(file, none)));
        const auto agreed = meant(*drive, std::format("({}, {}, {}) loses all that is on it", drive->model.empty() ? "a drive" : drive->model, bytes(drive->bytes),
                                                      drive->serial.empty() ? std::string{"no serial number"} : "serial number " + drive->serial));
        if (!agreed) return refused(agreed.error());
        if (!*agreed) return not_agreed();

        fs::path from = file;
        struct Made {
            fs::path at;
            ~Made() {
                std::error_code none;
                if (!at.empty()) fs::remove(at, none);
            }
        } made;
        if (!image) {
            fs::create_directories(home_.systems(), none);
            from = made.at = home_.systems() / std::format("for-a-drive-{:08x}.img", std::random_device{}());
            const auto medium  = asked_for(from, *way_of(from.filename().string()));
            const auto written = medium ? made_plain(source, *medium) : std::unexpected(medium.error());
            if (!written) return refused(written.error());
            if (const auto size = fs::file_size(from, none); size > drive->bytes) return refused(larger(size));
        }
        // Making an image takes a while, so does a password: it is asked last whether that is still the drive, and nothing uses it.
        bool       begun = false;
        const auto done  = put_onto(drive->device, from, std::ref(telling_), [&] { return still_is(*drive).transform([&] { begun = true; }); });
        if (!done) return no(begun ? "it is not written whole, and nothing starts from it" : "nothing was written", done.error());
        if (t_.json()) return give(Json{{"written", source}, {"device", drive->device}, {"serial", drive->serial}});
        did("{} is on {}: a computer starts from it", source, drive->device);
        return 0;
    }

    const Typed& t_;
    Home         home_;
    mutable Telling telling_ {t_.json()};
    Systems      systems_;
    Done         done_ {t_.command, {}};
};

}  // namespace

std::optional<int> of_the_images(const Typed& t) {
    constexpr std::string_view those[] = {"system.export", "system.import", "system.write"};
    if (!std::ranges::contains(those, t.verb())) return std::nullopt;
    if (Outside::of_this_run()) return refuse("nothing was done", {{std::format("luban {}", t.command), "names files of your owner's computer, and is not done for a run", "your owner gives it, outside of every run"}}, t.json());
    const auto home = Home::of_this_person();
    if (!home) return refuse("nothing was done", {{"luban's directory", home.error(), {}}}, t.json());
    // A drive is this computer's, and so is an image that is written to one.
    if (systems_are_elsewhere() && t.verb() != "system.write") {
        const auto words = t.again();
        Files      files {words.size() - (t.verb() == "system.export" ? 1 : t.words.size())};
        if (const auto kernel = std::ranges::find(words, "--kernel"); kernel != words.end()) files.push_back(static_cast<std::size_t>(kernel - words.begin()) + 1);
        if (const auto status = in_their_linux(*home, words, t.verb() == "system.import" ? Needs::nothing : Needs::systems, t.json(), files)) return told_from_there(*home, {t.command, t.value("--name").value_or("")}, *status);
    }
    return Command{t, *home}.run();
}

}  // namespace luban

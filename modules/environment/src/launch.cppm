// luban.environment.launch: what starts a file here, where the kernel does not: by the runners a person has written and those
// luban knows, with the programs the path has.
export module luban.environment.launch;

import std;
export import luban.home;
export import luban.run.record;
export import luban.runner;

export namespace luban {

// For whoever asks for a run: the file is read, and the runners' programs are looked for, where they are; a kernel of its own
// is said where nothing else starts it. Nothing where the system starts the file itself, and where nothing that is here
// does; what a person has written wrong is said.
// The programs of this computer, as `linux-x86_64`; empty where that is not known.
const std::string& format_here();
std::expected<std::vector<Through>, Problems> through_here(const std::string& file, const std::optional<Home>& home);

// What would start such a file, for a person who is told that nothing does.
std::string what_would(const Kind& kind, const std::optional<Home>& home);
// Before it is tried: that a file is of another system and nothing known here starts it. The system itself may, where
// somebody has told it how.
std::optional<subos::Problem> not_known_to_start(const std::string& file, const std::optional<Home>& home);

}  // namespace luban

module :private;

import luban.environment.catalog;
import mcpplibs.os.env;

namespace luban {

namespace os = mcpplibs::os;

// What the kernel here starts: the loader of images is one of its programs. Empty where this program has none.
const std::string& format_here() {
    static const auto format = [] {
        const auto loader = os::env::loader();
        const auto kind   = loader ? kind_of(loader->string()) : std::nullopt;
        return kind ? format_of(*kind) : std::string{};
    }();
    return format;
}

namespace {

// A person's come first.
std::vector<Runner> runners(const std::optional<Home>& home, Problems& wrong) {
    std::vector<Runner>                out;
    std::vector<std::filesystem::path> files;
    std::error_code                    none;
    if (home)
        for (const auto& one : std::filesystem::directory_iterator{home->runners(), none})
            if (one.path().extension() == ".toml") files.push_back(one.path());
    std::ranges::sort(files);
    for (const auto& file : files) {
        const auto text = read_file(file);
        if (!text || !*text) continue;
        Written written {**text};
        out.push_back(read_runner(written, file.stem().string()));
        for (auto& p : written.problems()) wrong.push_back({std::format("runners/{}: {}", file.filename().string(), p.where), std::move(p.what), std::move(p.help)});
    }
    for (const auto& r : known().runners)
        if (!std::ranges::contains(out, r.name, &Runner::name)) out.push_back(r);
    return out;
}

std::optional<std::string> program_of(const Runner& r) {
    if (r.program.empty()) return std::nullopt;
    if (plain(r.program.front()).contains('/')) return plain(r.program.front());
    const auto found = os::env::find_executable(r.program.front());
    return found ? std::optional{plain(found->string())} : std::nullopt;
}

}  // namespace

std::expected<std::vector<Through>, Problems> through_here(const std::string& file, const std::optional<Home>& home) {
    std::vector<Through> out;
    const auto kind   = kind_of(file);
    const auto format = kind ? format_of(*kind, format_here()) : std::string{};
    if (format.empty() || format == kOk || format_here().empty() || format == format_here()) return out;
    Problems wrong;
    const auto all = runners(home, wrong);
    if (!wrong.empty()) return std::unexpected(std::move(wrong));
    const auto found = way(format, format_here(), all, [](const Runner& r) { return r.kernel == "linux" || program_of(r).has_value(); });
    if (!found) return out;
    // What a machine starts there it has to find there: a runner of this system's is none of its programs.
    if (found->size() > 1 && std::ranges::any_of(*found, [](const Runner& r) { return !r.kernel.empty(); })) return out;
    for (const auto& r : *found) {
        out.push_back({.name = r.name, .command = {}, .kernel = r.kernel});
        if (!r.kernel.empty()) continue;
        out.back().command.push_back(*program_of(r));
        out.back().command.append_range(r.program | std::views::drop(1));
    }
    return out;
}

std::optional<subos::Problem> not_known_to_start(const std::string& file, const std::optional<Home>& home) {
    const auto kind   = kind_of(file);
    const auto format = kind ? format_of(*kind, format_here()) : std::string{};
    if (format.empty() || format == kOk || format_here().empty() || format == format_here()) return std::nullopt;
    if (const auto by = through_here(file, home); by && !by->empty()) return std::nullopt;
    return subos::Problem{file, std::format("is {}, and nothing known here starts it", name_of(*kind)), what_would(*kind, home)};
}

std::string what_would(const Kind& kind, const std::optional<Home>& home) {
    Problems wrong;
    const auto found = way(format_of(kind, format_here()), format_here(), runners(home, wrong), [](const Runner&) { return true; });
    if (!found || found->empty())
        return home ? std::format("no runner is known for it; one is written in {}", home->runners().string()) : "no runner is known for it";
    std::string names, install, kernel;
    for (const auto& r : *found) {
        if (!r.kernel.empty()) kernel = r.kernel;
        else {
            names += std::format("{}{}", names.empty() ? "" : " and ", r.name);
            if (!program_of(r) && !r.package.empty()) install += " " + r.package.substr(r.package.find(':') + 1);
        }
    }
    if (!kernel.empty())
        return std::format("{} in a {} of its own would run it, which finds none of this system's programs: state an environment with `kernel = \"{}\"` and what it needs",
                           names, kernel, kernel);
    return std::format("{} would start it{}{}", names, install.empty() ? "" : ": xlings install", install);
}

}  // namespace luban

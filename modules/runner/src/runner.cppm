// luban.runner: what starts a program this system does not (opensubos, chapter 7). A program is of a format: a
// system and a processor. A runner starts programs of some formats and is itself of one; or it is a kernel, which a
// machine of its own runs. So what starts a program is a way: from its format to a runner of it, from that one's
// format to the next, until one that is started here. A function of its arguments: which runners there are, and which of
// them can be used, whoever asks knows.
export module luban.runner;

import std;
export import luban.runner.format;

export namespace luban {

struct Runner {
    std::string              name;
    std::vector<std::string> runs;       // the formats it starts
    std::string              on;         // the format it is of itself
    std::vector<std::string> program;    // what starts it; the program's file and its arguments come after
    std::string              kernel;     // or a kernel, by its name
    std::string              package;    // what brings it
    bool operator==(const Runner&) const = default;
};

// Of an image, which its loader starts wherever there is one.
inline constexpr std::string_view kOk = "ok";
// `windows-x86_64`, `linux-aarch64`, `macos-arm64`, `ok`; empty for what has none: a script, or what is not known. Of a file for
// several processors the one `here` is of, where that is among them.
std::string format_of(const Kind& kind, std::string_view here = {});

// The runners from the program's own to the one that is started here, where the kernel starts programs of the format
// `here`: as few as can be, and a kernel of its own only where nothing else does it. Empty where the program needs none;
// nothing where no runner that is `usable` leads here. `${arch}` in what one runs is the processor here.
std::optional<std::vector<Runner>> way(std::string_view format, std::string_view here, std::span<const Runner> runners,
                                       const std::function<bool(const Runner&)>& usable);

}  // namespace luban

module :private;

namespace luban {

std::string format_of(const Kind& kind, std::string_view here) {
    for (const auto& other : kind.also)
        if (auto one = format_of({kind.form, kind.system, other, {}}); one == here) return one;
    if (kind.form == Form::image) return std::string{kOk};
    if (kind.form != Form::native || kind.processor.empty()) return {};
    const auto system = kind.system | std::views::transform([](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : c == ' ' ? '-' : c; })
                      | std::ranges::to<std::string>();
    return std::format("{}-{}", system, system == "macos" && kind.processor == "aarch64" ? "arm64" : kind.processor);
}

std::optional<std::vector<Runner>> way(std::string_view format, std::string_view here, std::span<const Runner> runners,
                                       const std::function<bool(const Runner&)>& usable) {
    constexpr std::size_t kKernel = 100;    // more than any way without one is long
    struct Found { std::size_t far { 0 }; std::vector<Runner> by; };
    // One system calls a processor by another name than the rest do.
    const auto called    = here.substr(std::min(here.size(), here.rfind('-') + 1));
    const auto processor = called == "arm64" ? std::string_view{"aarch64"} : called;
    const auto runs = [&](const Runner& r, std::string_view one) {
        return std::ranges::any_of(r.runs, [&](std::string f) {
            if (const auto at = f.find("${arch}"); at != f.npos) f.replace(at, 7, processor);
            return f == one;
        });
    };
    // The nearest format first, and each once: what it is reached by then is the shortest there is.
    std::map<std::string, Found, std::less<>> open {{std::string{format}, {}}};
    std::set<std::string, std::less<>>        closed;
    while (!open.empty()) {
        const auto nearest = std::ranges::min_element(open, {}, [](const auto& one) { return one.second.far; });
        const auto [at, found] = *nearest;
        open.erase(nearest);
        if (at == here || at == kOk) return found.by;
        closed.insert(at);
        for (const auto& r : runners) {
            if (closed.contains(r.on) || !runs(r, at) || !usable(r)) continue;
            const auto far = found.far + (r.kernel.empty() ? 1 : kKernel);
            const auto old = open.find(r.on);
            if (old != open.end() && old->second.far <= far) continue;
            auto by = found.by;
            by.push_back(r);
            open.insert_or_assign(r.on, Found{far, std::move(by)});
        }
    }
    return std::nullopt;
}

}  // namespace luban

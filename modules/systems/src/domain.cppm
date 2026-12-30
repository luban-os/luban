// luban.systems.domain: xlings as it works on the systems of a person: in the directory all of them have their packages in, which it finds
// at `/xlings` as they do, in an environment of luban's that holds that, the least of a Linux for the steps of a package, and nothing else
// of this system. So a system is the same wherever it is made, and no program of this one's has to give it a root.
export module luban.systems.domain;

import std;
export import luban.systems.xlings;
import luban.home;

export namespace luban {

inline constexpr std::string_view kDomain = "/xlings", kCarried = "/carried";

// `here`: the one of this person, which lays that directory out and brings it to what it is itself, with its settings and its index.
// `carried`: a directory of this system's, found at `kCarried` there. Where that one lays none out for another to start it in, it works on
// the systems itself, by a root it asks this system for, and it is what comes back.
std::expected<Xlings, Problems> in_the_domain(const Home& home, const Xlings& here, std::stop_token over = {}, const Sink& tell = {}, const std::string& carried = {});

}  // namespace luban

module :private;

import luban.environment.beginning;
import luban.home.programs;

namespace luban {

std::expected<Xlings, Problems> in_the_domain(const Home& home, const Xlings& here, std::stop_token over, const Sink& tell, const std::string& carried) {
    const auto said = here.ask("domain_prepare", {{"at", kDomain}}, tell);
    // An older one does not know the word; and one whose own directory has that name, or lies beside one that has it, shares the packages of
    // that with its systems as long as it is at work itself. Whatever else it says is why nothing is made.
    std::error_code none;
    if (const auto knows = [](const subos::Problem& p) { return !p.what.contains("unknown capability"); }; !said && !std::filesystem::exists(kDomain, none) && std::ranges::all_of(said.error(), knows))
        return std::unexpected(said.error());
    const auto about = said ? said->last("domain").value_or(Json::object()) : Json::object();
    const auto text  = [&](const char* name) { return about.value(name, std::string{}); };
    if (text("home").empty()) return here;
    const auto root = beginning(home);
    if (!root) return std::unexpected(root.error());
    if (const auto names = asks_names()) static_cast<void>(write_passing(std::filesystem::path{*root} / "etc/resolv.conf", *names));

    const auto place = [](std::string_view at, std::string from, bool write) { return Json{{"at", at}, {"here", std::move(from)}, {"write", write}}; };
    Json places = {place("/", *root, false), place(kDomain, text("home"), true), place("/tmp", text("home") + "/tmp", true)};
    if (!text("downloads").empty()) places.push_back(place(std::format("{}/data/runtimedir", kDomain), text("downloads"), true));
    if (!carried.empty()) places.push_back(place(kCarried, carried, false));
    // By the last of these a verb that names no system is told which one is meant.
    auto passes = about.value("passes", std::vector<std::string>{});
    passes.emplace_back("XLINGS_ACTIVE_SUBOS");
    const Json environment {{"places", std::move(places)}, {"sets", about.value("sets", Json::object())}, {"passes", std::move(passes)}, {"work", kDomain}};
    return Xlings{text("home"), std::move(over), {.before = command_of(Part::init, {std::string{kWithin}, environment.dump()}), .directory = std::string{kDomain}}};
}

}  // namespace luban

// luban.run.known: what luban knows of systems, of the tools a person has, of hosts and of programs (luban.run.facts),
// read. A person's own word on any of it comes first.
export module luban.run.known;

import std;
export import luban.run.description;

export namespace luban::run {

struct Known {
    std::vector<std::string> system, tools, apart;    // directories, by names that may begin with `~`
    std::vector<std::string> own;                     // those a run has of its own, where nothing else is there
    std::vector<std::string> copies;                  // files its home begins with
    std::map<std::string, std::vector<std::string>, std::less<>> hosts;    // by what they are for
};
const Known& known();

// What is known of a program by the name it is called by, and the names there are.
std::optional<Asked>            known_of(std::string_view program);
const std::vector<std::string>& known_programs();
// Of both texts: none, or this program was built with one that does not read.
Problems problems_of_known();

}  // namespace luban::run

module :private;

import luban.run.facts;

namespace luban::run {

namespace {

struct Read {
    Known                                          facts;
    std::map<std::string, Asked, std::less<>>      programs;
    std::vector<std::string>                       names;
    Problems                                       wrong;
};

Read read() {
    Read out;
    {
        Written file {kFacts};
        const auto list = [](Written& t, std::string_view name) { return t.words(name).value_or(std::vector<std::string>{}); };
        {
            auto system = file.table("system"), tools = file.table("tools"), home = file.table("home"), hosts = file.table("hosts");
            out.facts.system = list(system, "files");
            out.facts.own    = list(system, "own");
            out.facts.tools  = list(tools, "files");
            out.facts.apart  = list(tools, "apart");
            out.facts.copies = list(home, "copies");
            for (const auto& name : hosts.names()) out.facts.hosts.emplace(name, list(hosts, name));
        }
        out.wrong = file.problems();
    }
    Written file {kPrograms};
    for (const auto& name : file.names()) {
        auto table = file.table(name);
        out.programs.emplace(name, read_asked(table));
        out.names.push_back(name);
    }
    std::ranges::move(file.problems(), std::back_inserter(out.wrong));
    return out;
}

const Read& all() {
    static const Read once = read();
    return once;
}

}  // namespace

const Known&                    known() { return all().facts; }
const std::vector<std::string>& known_programs() { return all().names; }
Problems                        problems_of_known() { return all().wrong; }

std::optional<Asked> known_of(std::string_view program) {
    const auto it = all().programs.find(program);
    return it == all().programs.end() ? std::nullopt : std::optional{it->second};
}

}  // namespace luban::run

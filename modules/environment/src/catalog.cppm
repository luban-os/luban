// luban.environment.catalog: what luban knows of systems, of the tools a person has, of hosts, of programs and of what runs
// those of other systems. It is data, three TOML texts below; a person's own files say more, and are asked first.
export module luban.environment.catalog;

import std;
export import luban.environment.request;
export import luban.runner;

export namespace luban {

struct Known {
    std::vector<std::string> system, tools, apart;    // directories, by names that may begin with `~`
    std::vector<std::string> own;                     // those a run has of its own, where nothing else is there
    std::map<std::string, std::vector<std::string>, std::less<>> persons;    // of `system`, by the systems where a person fills them
    std::map<std::string, std::vector<std::string>, std::less<>> only;    // beneath these, what is shown of them; `*`: each there
    std::vector<std::string> copies;                  // files its home begins with
    std::map<std::string, std::vector<std::string>, std::less<>> hosts;    // by what they are for
    std::vector<Runner>      runners;
    std::vector<std::string> not_by_itself;           // the systems, as a file's format names them, whose programs luban confines when it is asked alone
};
const Known& known();
// Those of `Known::persons` on this system.
const std::vector<std::string>& persons_here();

// What is known of a program by the name it is called by, and the names there are.
std::optional<Asked>            known_of(std::string_view program);
const std::vector<std::string>& known_programs();
// A runner as a table of either says it; `name` is the table's, or the file's.
Runner read_runner(Written& table, std::string_view name);
// Of the texts: none, or this program was built with one that does not read.
Problems problems_of_known();

}  // namespace luban

module :private;

namespace luban {

namespace {

// `~` is the person's home. A directory that is not there is not given.
constexpr std::string_view kFacts = R"toml(
# `base = "host"`: what programs of a system cannot do without. Only read.
[system]
files = ["/usr", "/bin", "/sbin", "/lib", "/lib32", "/lib64", "/libx32", "/etc", "/opt", "/nix/store", "/gnu/store", "/snap"]
# Directories a run has of its own where nothing else is given at the name: empty at its start, gone with it.
own   = ["~", "/tmp", "/var/tmp"]
# Of those above, by the system as a file's format names it: what is there is a person's own (Homebrew) and none of the
# system's. It is given where the environment names it.
[system.persons]
macOS = ["/opt"]

# The same: where the tools of a person are.
[tools]
files = ["~/.xlings", "~/.local/bin", "~/.local/lib", "~/.local/share/claude", "~/.local/share/mise",
         "~/.local/share/pnpm", "~/.local/share/uv", "~/.local/pipx", "~/.cargo/bin", "~/.rustup", "~/.nvm", "~/.fnm",
         "~/.volta", "~/.bun", "~/.deno", "~/.pyenv", "~/.rbenv", "~/.sdkman", "~/.dotnet", "~/go/bin", "~/.nix-profile"]
# What tools keep for themselves: read as it is; what is written goes with the run. The settings beside it, which may
# hold a key, are not given.
apart = ["~/.mcpp", "~/.cargo/registry", "~/.npm/_cacache", "~/go/pkg", "~/.gradle/caches", "~/.gradle/wrapper",
         "~/.m2/repository", "~/.nuget/packages"]

# Directories above that hold more than tools: beneath each, only those named here are shown, and of the others that
# there is one. `*` is each directory there that programs are found in, and no other is there: an environment of xlings has
# a home of its own in it, and a person may have many.
[only]
"~/.xlings"         = ["abi.gen", "bin", "config", "data", "domains", "subos"]
"~/.xlings/subos/*" = [".shim-view", "bin", "content", "etc", "generations", "lib", "lib64", "share", "shim-records", "subos", "usr"]
"~/.deno"           = ["bin"]
"~/.dotnet"         = ["host", "packs", "sdk", "sdk-manifests", "shared", "templates", "tools", "toolResolverCache"]

# Where programs are of these systems, luban confines none by itself: what is held there cannot look at the directories its own
# lie in, and without that `git` and `node` do not work for a person who is no administrator.
[held]
not_by_itself = ["Windows"]

# A run's own home begins with these. No key is among them.
[home]
copies = ["~/.gitconfig", "~/.config/git/config", "~/.config/git/ignore", "~/.gitignore_global"]

# Hosts by what they are for: `connect = ["models"]`.
[hosts]
models   = ["api.anthropic.com", "claude.ai", "platform.claude.com", "api.openai.com", "auth.openai.com", "chatgpt.com",
            "*.googleapis.com", "accounts.google.com", "openrouter.ai", "api.x.ai", "api.mistral.ai", "api.groq.com",
            "api.deepseek.com", "api.moonshot.ai", "api.moonshot.cn", "api.z.ai", "open.bigmodel.cn", "api.minimax.io",
            "api.minimaxi.com", "dashscope.aliyuncs.com", "dashscope-intl.aliyuncs.com", "models.dev"]
packages = ["github.com", "api.github.com", "codeload.github.com", "*.githubusercontent.com", "gitlab.com", "gitcode.com",
            "*.gitcode.com", "gitee.com", "registry.npmjs.org", "registry.yarnpkg.com", "pypi.org", "files.pythonhosted.org",
            "crates.io", "index.crates.io", "static.crates.io", "proxy.golang.org", "sum.golang.org", "repo.maven.apache.org",
            "repo1.maven.org", "plugins.gradle.org", "rubygems.org", "nuget.org", "*.nuget.org", "ghcr.io", "xlings.d2learn.org"]
)toml";

// What starts programs of other formats (luban.runner), by its name, in the form of a person's runners/<name>.toml.
constexpr std::string_view kRunners = R"toml(
[wine]
runs    = ["windows-x86_64", "windows-i686"]
on      = "linux-x86_64"
program = ["wine"]
package = "xim:wine"

[qemu-aarch64]
runs    = ["linux-aarch64"]
on      = "linux-x86_64"
program = ["qemu-aarch64-static"]
package = "xim:qemu-user-aarch64"

[qemu-riscv64]
runs    = ["linux-riscv64"]
on      = "linux-x86_64"
program = ["qemu-riscv64-static"]
package = "xim:qemu-user-riscv64"

[linux]
runs    = ["linux-${arch}"]
on      = "ok"
kernel  = "linux"
package = "xim:linux-kernel-virt"
)toml";

// By the names programs are called by, in the form of a person's programs/<name>.toml. An agent program that is here
// runs `confined` where this system can hold it so. `again`: the words by which it goes on with its last session of the
// directory. `own_sandbox`: the words by which it makes no sandbox of its own, before what else it is told, where a run is
// `confined` and this system lets no program in one make another. `sessions`: where it writes down its work, of one that finds that by the directory alone; an agent that has a
// name has its own there. `resume`: the words by which it goes on with one of them, wherever that lies, and with what its last process left
// unfinished.
constexpr std::string_view kPrograms = R"toml(
[omp]
agent    = true
in       = "confined"
needs    = { files = [{ at = "~/.omp", write = true }], connect = ["models", "packages"] }
sessions = "~/.omp/agent/sessions"
again    = ["--continue"]
resume   = ["--restore", "${session}"]

[codex]
agent = true
in    = "confined"
again = ["resume", "--last"]
own_sandbox = ["-c", "sandbox_mode=\"danger-full-access\""]
needs = { files = [{ at = "~/.codex", write = true }], connect = ["models", "packages"], variables = ["OPENAI_API_KEY"] }

[gemini]
agent = true
in    = "confined"
again = ["--resume", "latest"]
needs = { files = [{ at = "~/.gemini", write = true }], connect = ["models", "packages"], variables = ["GEMINI_API_KEY", "GOOGLE_API_KEY"] }

[opencode]
agent = true
in    = "confined"
[opencode.needs]
files   = [{ at = "~/.config/opencode" }, { at = "~/.local/share/opencode", write = true }, { at = "~/.local/state/opencode", write = true }]
connect = ["models", "packages", "opencode.ai"]

[claude]
agent    = true
in       = "confined"
sessions = "~/.claude/projects"
again    = ["--continue"]
[claude.needs]
files     = [{ at = "~/.claude", write = true }]
copies    = ["~/.claude.json"]
connect   = ["models", "packages"]
variables = ["ANTHROPIC_API_KEY", "ANTHROPIC_AUTH_TOKEN"]

[wine]
needs = { files = [{ at = "~/.wine", apart = true }] }
)toml";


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
            auto system = file.table("system"), tools = file.table("tools"), home = file.table("home"), hosts = file.table("hosts"), only = file.table("only"), held = file.table("held");
            out.facts.not_by_itself = list(held, "not_by_itself");
            out.facts.system = list(system, "files");
            out.facts.own    = list(system, "own");
            auto persons = system.table("persons");
            for (const auto& name : persons.names()) out.facts.persons.emplace(name, list(persons, name));
            out.facts.tools  = list(tools, "files");
            out.facts.apart  = list(tools, "apart");
            out.facts.copies = list(home, "copies");
            for (const auto& name : hosts.names()) out.facts.hosts.emplace(name, list(hosts, name));
            for (const auto& name : only.names()) out.facts.only.emplace(name, list(only, name));
        }
        out.wrong = file.problems();
    }
    {
        Written file {kRunners};
        for (const auto& name : file.names()) {
            auto table = file.table(name);
            out.facts.runners.push_back(read_runner(table, name));
        }
        std::ranges::move(file.problems(), std::back_inserter(out.wrong));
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

Runner read_runner(Written& table, std::string_view name) {
    Runner out {.name = std::string{name}, .runs = table.words("runs").value_or(std::vector<std::string>{}), .on = table.word("on").value_or(""),
                .program = table.words_or_word("program").value_or(std::vector<std::string>{}), .kernel = table.word("kernel").value_or(""),
                .package = table.word("package").value_or("")};
    if (out.runs.empty()) table.say("runs", "is not stated", "the formats it starts, as in [\"windows-x86_64\"]");
    if (out.on.empty()) table.say("on", "is not stated", "the format it is of itself, as in linux-x86_64, or ok");
    if (out.program.empty() == out.kernel.empty()) table.say("program", "is stated together with a kernel, or neither is");
    return out;
}

const Known&                    known() { return all().facts; }
const std::vector<std::string>& known_programs() { return all().names; }
const std::vector<std::string>& persons_here() {
    static const auto here = [] {
        const auto it = known().persons.find(system_here());
        return it == known().persons.end() ? std::vector<std::string>{} : it->second;
    }();
    return here;
}
Problems                        problems_of_known() { return all().wrong; }

std::optional<Asked> known_of(std::string_view program) {
    const auto it = all().programs.find(program);
    return it == all().programs.end() ? std::nullopt : std::optional{it->second};
}

}  // namespace luban

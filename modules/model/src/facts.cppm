// luban.run.facts: what luban knows of systems, of the tools a person has, of hosts and of programs, as data: two TOML
// texts, read by luban.run.known. A person's own files say more, and are asked first.
export module luban.run.facts;

import std;

export namespace luban::run {

// `~` is the person's home. A directory that is not there is not given.
inline constexpr std::string_view kFacts = R"toml(
# `base = "host"`: what programs of a system cannot do without. Only read.
[system]
files = ["/usr", "/bin", "/sbin", "/lib", "/lib32", "/lib64", "/libx32", "/etc", "/opt", "/nix/store", "/gnu/store", "/snap"]
# Directories a run has of its own where nothing else is given at the name: empty at its start, gone with it.
own   = ["~", "/tmp", "/var/tmp"]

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

// What starts programs of other formats (luban.run.runners), by its name, in the form of a person's runners/<name>.toml.
inline constexpr std::string_view kRunners = R"toml(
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
// runs `confined` where this system can hold it so. `sessions`: where it writes down its work, of one that finds that by the
// directory alone; an agent that has a name has its own there.
inline constexpr std::string_view kPrograms = R"toml(
[omp]
agent    = true
in       = "confined"
needs    = { files = [{ at = "~/.omp", write = true }], connect = ["models", "packages"] }
sessions = "~/.omp/agent/sessions"

[codex]
agent = true
in    = "confined"
needs = { files = [{ at = "~/.codex", write = true }], connect = ["models", "packages"], variables = ["OPENAI_API_KEY"] }

[gemini]
agent = true
in    = "confined"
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
[claude.needs]
files     = [{ at = "~/.claude", write = true }]
copies    = ["~/.claude.json"]
connect   = ["models", "packages"]
variables = ["ANTHROPIC_API_KEY", "ANTHROPIC_AUTH_TOKEN"]

[wine]
needs = { files = [{ at = "~/.wine", apart = true }] }
)toml";

// A skill that has been tried is trusted once it has solved its problem so many times in a row.
inline constexpr std::uint32_t kSolvedToTrust = 3;
// A skill is read whole, by those who did not write it: this much at most.
inline constexpr std::size_t kSkillFiles = 256, kSkillBytes = 16 * 1024 * 1024;

// What is a secret in text (luban.run.secrets), in the form of a person's secrets.toml, which adds to these.
inline constexpr std::string_view kSecrets = R"toml(
# A key known by how it begins: `least` is its length at the shortest, the beginning with it. `after` is a word that
# stands before it and is no part of it, `header` the name of a header that stands before that word on its line. `of`
# says what the key is made of: "capitals", a word of exactly `least` capitals and digits; "base64".
form = [
    { kind = "anthropic",    begins = "sk-ant-",     least = 24 },
    { kind = "openai",       begins = "sk-",         least = 20 },
    { kind = "github",       begins = "ghp_",        least = 36 },
    { kind = "github",       begins = "gho_",        least = 36 },
    { kind = "github",       begins = "ghu_",        least = 36 },
    { kind = "github",       begins = "ghs_",        least = 36 },
    { kind = "github",       begins = "ghr_",        least = 36 },
    { kind = "github",       begins = "github_pat_", least = 30 },
    { kind = "gitlab",       begins = "glpat-",      least = 26 },
    { kind = "slack",        begins = "xoxb-",       least = 20 },
    { kind = "slack",        begins = "xoxa-",       least = 20 },
    { kind = "slack",        begins = "xoxp-",       least = 20 },
    { kind = "slack",        begins = "xoxr-",       least = 20 },
    { kind = "slack",        begins = "xoxs-",       least = 20 },
    { kind = "aws",          begins = "AKIA",        least = 20, of = "capitals" },
    { kind = "aws",          begins = "ASIA",        least = 20, of = "capitals" },
    { kind = "google",       begins = "AIza",        least = 39 },
    { kind = "google",       begins = "ya29.",       least = 30 },
    { kind = "huggingface",  begins = "hf_",         least = 34 },
    { kind = "npm",          begins = "npm_",        least = 36 },
    { kind = "pypi",         begins = "pypi-",       least = 40 },
    { kind = "sendgrid",     begins = "SG.",         least = 50 },
    { kind = "stripe",       begins = "sk_live_",    least = 24 },
    { kind = "stripe",       begins = "rk_live_",    least = 24 },
    { kind = "stripe",       begins = "sk_test_",    least = 24 },
    { kind = "digitalocean", begins = "dop_v1_",     least = 40 },
    { kind = "shopify",      begins = "shpat_",      least = 32 },
    { kind = "jwt",          begins = "eyJ",         least = 36 },
    { kind = "bearer",       after = "Bearer ",       least = 20 },
    { kind = "basic",        after = "Basic ",        least = 16, header = "authorization", of = "base64" },
]
# A value under a name that ends in one of these, in any case, `-` read as `_`.
names = ["token", "apikey", "api_key", "secret", "secret_key", "secretkey", "access_key", "accesskey", "private_key",
         "privatekey", "password", "passwd", "passphrase", "_pwd", "_auth", "authtoken", "credential", "credentials"]
# The same, for a line as of a shell or a file of variables (`NAME=value`) alone.
env_names = ["_pass"]
# Such a line alone, and a weak sign: much that is no secret is named so. A value that is a name or a number stays.
weak_names = ["_key"]
# Of the names above, those whose value a program makes: it has no spaces, and a name as code writes one (`response2`)
# is not it. What stands under the others a person may have made of words: without quotes it ends with its line.
made_names = ["token", "key"]
)toml";

}  // namespace luban::run

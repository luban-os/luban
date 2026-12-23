// luban.run.facts: what luban knows of systems, of the tools a person has, of hosts and of programs, as data: two TOML
// texts, read by luban.run.known. A person's own files say more, and are asked first.
export module luban.run.facts;

import std;

export namespace luban::run {

// `~` is the person's home. A directory that is not there is not given.
inline constexpr std::string_view kFacts = R"toml(
# `base = "host"`: what programs of a system cannot do without. Only read.
[system]
files = ["/usr", "/bin", "/sbin", "/lib", "/lib32", "/lib64", "/libx32", "/etc", "/opt", "/nix/store", "/gnu/store",
         "/snap", "/run/xlings"]
# Directories a run has of its own where nothing else is given at the name: empty at its start, gone with it.
own   = ["~", "/tmp", "/var/tmp"]

# The same: where the tools of a person are.
[tools]
files = ["~/.xlings", "~/.local/bin", "~/.local/lib", "~/.local/share/claude", "~/.local/share/mise",
         "~/.local/share/pnpm", "~/.local/share/uv", "~/.local/pipx", "~/.cargo/bin", "~/.rustup", "~/.nvm", "~/.fnm",
         "~/.volta", "~/.bun", "~/.deno", "~/.pyenv", "~/.rbenv", "~/.sdkman", "~/.dotnet", "~/go/bin", "~/.nix-profile"]
# What tools keep for themselves: read as it is; what is written goes with the run.
apart = ["~/.mcpp", "~/.cargo/registry", "~/.npm", "~/go/pkg", "~/.gradle", "~/.m2", "~/.nuget"]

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
// runs `confined` where this system can hold it so.
inline constexpr std::string_view kPrograms = R"toml(
[omp]
agent = true
in    = "confined"
needs = { files = [{ at = "~/.omp", write = true }], connect = ["models", "packages"] }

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
agent = true
in    = "confined"
[claude.needs]
files     = [{ at = "~/.claude", write = true }]
copies    = ["~/.claude.json"]
connect   = ["models", "packages"]
variables = ["ANTHROPIC_API_KEY", "ANTHROPIC_AUTH_TOKEN"]

[wine]
needs = { files = [{ at = "~/.wine", apart = true }] }
)toml";

}  // namespace luban::run

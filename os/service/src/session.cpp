module luban.service.session;

import std;
import nlohmann.json;
import luban.platform;
import luban.platform.stream;
import luban.okelf;
import luban.journal;
import luban.subos.home_view;
import luban.subos.ports;
import luban.subos.roles;
import luban.subos.root;
import luban.subos.rootfs;
import luban.subos.root_etc;
import luban.subos.root_view;
import luban.subos.located;
import luban.subos.policy;
import luban.subos.policy_store;
import luban.subos.persona;
import luban.subos.spec;
import luban.subos.caps;
import luban.subos.door;
import luban.subos.tools;
import luban.subos.session;
import luban.subos.broker;
import luban.subos.backend;
import luban.subos.backend.provider;
import luban.service.port;
import luban.service.events;
import luban.service;

namespace luban::service::session {

namespace {

namespace sp = luban::subos::spec;
namespace rf = luban::subos::rootfs;
namespace pol = luban::subos::policy;
using luban::subos::HomeView;

// Where session-init -- the xlings of this home -- is inside every root, and the client its
// processes reach on PATH.
constexpr std::string_view kSessionInitPath = "/run/xlings/xlings";

int failed_(const Sink& sink, std::string text, std::string hint = {}) {
    if (sink) sink(error(std::move(text), std::move(hint)));
    return luban::subos::session::kExitSetup;
}

// The view the generation in effect was presented with: its content table's `view`.
std::expected<nlohmann::json, std::string> current_view_(const fs::path& scope_dir) {
    const auto gen = rf::current(scope_dir);
    if (!gen) return std::unexpected("it has no generation in effect");
    const auto record = scope_dir / "generations" / std::format("{}.content.json", *gen);
    const auto text = luban::platform::read_file(record);
    if (!text) return std::unexpected(std::format("generation {} names no content table ({})", *gen, record.string()));
    const auto content = nlohmann::json::parse(*text, nullptr, false);
    const int n = content.is_object() ? content.value("content", 0) : 0;
    if (n <= 0) return std::unexpected(std::format("generation {} names no content table", *gen));
    const auto file = scope_dir / "content" / std::format("{}.json", n);
    const auto table_text = luban::platform::read_file(file);
    if (!table_text) return std::unexpected(std::format("{} could not be read", file.string()));
    const auto table = nlohmann::json::parse(*table_text, nullptr, false);
    if (!table.is_object() || !table.contains("view")) return std::unexpected(file.string() + " has no `view`");
    return table["view"];
}

// A running root view brought to the generation in effect (an install inside the root made one).
std::expected<void, std::string> refresh_(luban::subos::root_view::View& view, const fs::path& scope_dir,
                                          std::span<const int, 3> target) {
    auto plan = current_view_(scope_dir);
    if (!plan) return std::unexpected("root refresh failed: " + plan.error());
    return view.refresh(target, *plan);
}

// The xlings of this home inside the root, read-only at kSessionInitPath; a dynamically linked
// build's loader and library directories only where the root's view already holds them.
std::expected<std::vector<sp::MountOp>, std::string> client_mounts_(const fs::path& xlings,
                                                                    const luban::subos::root_view::View& view) {
    std::vector<sp::MountOp> out;
    std::error_code ec;
    const auto exe = fs::canonical(xlings, ec);
    if (ec) return std::unexpected(std::format("{}: {}", xlings.string(), ec.message()));
    out.push_back({sp::MountKind::RoBind, exe.string(), std::string(kSessionInitPath)});
    const auto info = luban::okelf::read(exe);
    if (!info) return out;
    std::set<std::string> dirs;
    if (!info->interpreter.empty()) dirs.insert(fs::path(info->interpreter).parent_path().string());
    for (auto p : info->searchPaths) {
        if (const auto pos = p.find("$ORIGIN"); pos != std::string::npos) p.replace(pos, 7, exe.parent_path().string());
        dirs.insert(p);
    }
    for (const auto& d : dirs) {
        if (d.empty() || !fs::is_directory(d, ec)) continue;
        const bool system = std::ranges::any_of(std::array{"/usr", "/bin", "/lib", "/lib64"}, [&](std::string_view top) {
            return d == top || d.starts_with(std::string(top) + "/");
        });
        if (system) continue;
        const auto path = fs::path(d).lexically_normal();
        const bool held = std::ranges::any_of(view.bindings(), [&](const auto& binding) {
            if (binding.source != binding.destination) return false;
            const auto relative = path.lexically_relative(binding.source);
            return path == binding.source || (!relative.empty() && !relative.is_absolute() && *relative.begin() != "..");
        });
        if (!held)
            return std::unexpected("the session client needs a runtime directory outside this root's checked closure: " + d);
    }
    return out;
}

// What must match for a call to join the running session: everything that isolates, nothing that
// varies per call.
std::string digest_(const sp::SandboxSpec& sb, const sp::Request& request, const pol::Policy& policy) {
    auto stable = sb;
    std::erase_if(stable.mounts, [&](const sp::MountOp& mount) {
        return std::ranges::find(request.root_mounts, mount) != request.root_mounts.end();
    });
    auto j = stable.describe();
    j["root_scope"] = request.instance;
    j["root_instance"] = request.instance_dir.generic_string();
    j["root_policy"] = pol::to_json(policy);
    for (auto k : {"argv", "env", "cwd", "degraded"}) j.erase(k);
    return std::format("{:016x}", std::hash<std::string>{}(j.dump()));
}

std::vector<std::string> rw_sources_(const pol::Policy& policy) {
    std::vector<std::string> out;
    if (policy.observe == pol::Observe::Off || policy.observe == pol::Observe::Basic) return out;
    for (const auto& m : policy.mounts)
        if (m.rw) out.push_back(m.src);
    return out;
}

void refused_(const Sink& sink, const sp::Refusal& refusal) {
    const auto& u = refusal.missing.front();
    if (refusal.missing.size() == 1 && (u.dimension == "backend" || u.dimension == "storage" || u.dimension == "root")) {
        if (sink) sink(error(u.reason, u.fix));
        return;
    }
    std::string text = "cannot enter: the policy requires what this host cannot provide";
    std::string hint;
    for (const auto& m : refusal.missing) {
        text += std::format("\n  ✗ {}: {}", m.dimension, m.reason);
        if (!m.fix.empty() && hint.find(m.fix) == std::string::npos) hint += (hint.empty() ? "" : "; ") + m.fix;
    }
    if (sink) sink(error(std::move(text), std::move(hint)));
}

// The zone a neutral identity's TZ names (Luban design §C4): the proxy's exit, asked through the
// proxy and kept a day in the persona; UTC whenever it cannot be asked, never the host's zone.
std::string zone_(const HomeView& home, const Port& port, std::string_view name, const pol::Policy& policy,
                  luban::subos::persona::Persona& persona) {
    const bool via_proxy = policy.tz == "proxy" || (policy.tz.empty() && policy.net == pol::Net::Proxy);
    if (!via_proxy) {
        const auto zone = luban::subos::persona::normalize_zone(policy.tz);
        return zone.empty() ? std::string("UTC") : zone;
    }
    if (policy.proxy.empty()) return "UTC";
    const auto now = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    if (persona.tz_proxy == policy.proxy && !persona.tz_zone.empty() && now - persona.tz_at < 86400) return persona.tz_zone;
    const auto curl = luban::subos::door::first_tool("curl", home, luban::subos::Ports{});
    if (!curl) return "UTC";
    auto bundle = luban::subos::tools::payload_file(home, "ca-certificates", "cacert.pem");
    if (!bundle && port.terminal({"install", "xim:ca-certificates", "-y", "-q"}) == 0)
        bundle = luban::subos::tools::payload_file(home, "ca-certificates", "cacert.pem");
    if (!bundle) return "UTC";
    const auto url = policy.geo_lookup.empty() ? std::string("https://ipinfo.io/timezone") : policy.geo_lookup;
    std::vector<std::string> argv{curl->bin.string(), "-fsS", "--max-time", "8", "--cacert", bundle->string(),
                                  "--proxy", policy.proxy, url};
    std::string out;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    const int rc = luban::platform::stream::run(
        argv, [&](std::string_view channel, std::string_view bytes) { if (channel == "stdout") out.append(bytes); },
        [&] { return std::chrono::steady_clock::now() > deadline; });
    while (!out.empty() && std::isspace(static_cast<unsigned char>(out.back()))) out.pop_back();
    const auto zone = rc == 0 ? luban::subos::persona::normalize_zone(out) : std::string{};
    if (zone.empty()) return "UTC";
    persona.tz_proxy = policy.proxy;
    persona.tz_zone = zone;
    persona.tz_at = now;
    (void)luban::subos::persona::write(home, name, persona);
    return zone;
}

std::map<std::string, std::string> broker_env_(std::map<std::string, std::string> env, const fs::path& home,
                                               std::string_view name) {
    for (auto k : {"XLINGS_SUBOS_MODE", "XLINGS_PROJECT_DIR", "XLINGS_SESSION_FD"}) env.erase(k);
    env["XLINGS_HOME"] = home.string();
    env["XLINGS_ACTIVE_SUBOS"] = std::string(name);
    env["XLINGS_NON_INTERACTIVE"] = "1";
    return env;
}

}  // namespace

nlohmann::json to_json(const Request& r) {
    nlohmann::json j{{"argv", r.argv}, {"persist", r.persist}, {"user", r.user}, {"detached", r.detached},
                     {"ttl", r.ttl}, {"cwd", r.cwd}, {"env", r.env}, {"mounts", r.mounts}};
    if (r.timeout) j["timeout_ms"] = r.timeout->count();
    return j;
}

Request request_from_json(const nlohmann::json& j) {
    Request r;
    if (!j.is_object()) return r;
    r.argv = j.value("argv", std::vector<std::string>{});
    r.persist = j.value("persist", std::string("all"));
    r.user = j.value("user", std::string{});
    r.detached = j.value("detached", false);
    r.ttl = j.value("ttl", 0);
    r.cwd = j.value("cwd", std::string{});
    r.env = j.value("env", std::map<std::string, std::string>{});
    r.mounts = j.value("mounts", std::vector<std::string>{});
    if (j.contains("timeout_ms")) r.timeout = std::chrono::milliseconds(j.value("timeout_ms", 0));
    return r;
}

int enter(const fs::path& home_dir, const Port& port, std::string_view name_view, const Request& r, const Sink& sink) {
    const std::string name(name_view);
    if constexpr (!luban::platform::is_linux)
        return failed_(sink, std::format("{} is entered as a Linux root; this host is not Linux", name),
                       std::format("luban enter {} --mode machine", name));
    const HomeView home{home_dir};

    // A system in a prefix domain: the luban placed in that domain enters it.
    if (const auto at = luban::subos::locate(home, name); at.domain)
        return port.terminal({"subos", "__owner-run", name, "--", "luban-native", "__root-session", name, to_json(r).dump()});

    const auto kind = luban::subos::root::read_kind(home_dir, name);
    if (!kind) return failed_(sink, kind.error());
    if (*kind != luban::subos::roles::Kind::Rootfs)
        return failed_(sink, std::format("'{}' is not a system: an environment of xlings is entered with xlings", name),
                       std::format("xlings subos use {}", name));
    const auto scope_dir = home.instance(name);

    // What this system may do: its policy file, else `dev`.
    const auto preset = luban::subos::policy_store::has_file(home, name) ? std::optional<pol::Preset>{}
                                                                         : std::optional(pol::Preset::Dev);
    pol::Overrides overrides;
    {
        const char* user_home = std::getenv("HOME");
        std::error_code cec;
        const auto cwd = fs::current_path(cec).generic_string();
        for (const auto& spec : r.mounts) {
            auto mount = pol::parse_mount(spec, user_home ? user_home : "", cwd);
            if (!mount) return failed_(sink, std::format("--mount {}: {}", spec, mount.error()));
            overrides.mounts.push_back(std::move(*mount));
        }
    }
    auto effective = luban::subos::policy_store::effective(home, name, preset, overrides, kVersion);
    if (!effective) return failed_(sink, effective.error());
    auto policy = std::move(*effective);

    const char* login_name = std::getenv("USER");
    std::string user = login_name ? login_name : "";
    if (user.empty()) user = "user";
    sp::Request request{.instance = name, .instance_dir = scope_dir, .user = user,
                        .host_env = luban::platform::environment()};
    request.interactive = luban::platform::stdin_is_terminal() && !r.detached;
    request.argv = r.argv;
    request.persist = sp::persist_from_string(r.persist).value_or(sp::Persist::All);
    request.explicit_env = r.env;
    request.cwd = r.cwd;
    if (policy.grants.contains("gpu")) {
        if (auto devices = luban::subos::door::devices("gpu")) {
            request.gpu_nodes = std::move(devices->nodes);
            request.gpu_views = std::move(devices->views);
        } else {
            request.gpu_absent = devices.error();
        }
    }
    // Keeping less than everything is an overlay, which bwrap has from 0.10: a package, brought first.
    if (request.persist != sp::Persist::All) {
        const auto overlays = [&] {
            return std::ranges::any_of(luban::subos::caps::bwrap_candidates(home, luban::subos::Ports{}),
                                       [](const luban::subos::caps::Backend& b) { return b.usable && b.overlay; });
        };
        if (!overlays() && (port.terminal({"install", "xim:bwrap", "-y", "-q"}) != 0 || !overlays()))
            return failed_(sink, "no bwrap here has overlays, which keeping less than everything needs",
                           std::format("xlings install bwrap, or enter {} keeping everything", name));
    }

    // Its own tree, as its own /: its login, shell, prompt, machine-id, zone and host name.
    request.root = luban::subos::root::tree_of(home_dir, name);
    if (std::error_code uec; fs::is_symlink(request.root / "usr", uec))
        if (auto laid = rf::lay_out(request.root, rf::usr_of(scope_dir), home_dir); !laid) return failed_(sink, laid.error());
    const auto etc = request.root / "etc";
    const auto who = r.user.empty() ? luban::subos::root_etc::login_user(etc) : r.user;
    if (who != "root") {
        const auto login = luban::subos::root_etc::find_user(etc, who);
        if (!login) return failed_(sink, std::format("'{}' has no user '{}'", name, who), std::format("luban enter {} --user root", name));
        request.root_login = {login->name, login->uid, login->gid, login->home};
    }
    request.shell = luban::subos::root_etc::login_shell(request.root, who);
    (void)luban::subos::root_etc::ensure_prompt_script(etc);
    if (policy.identity != pol::Identity::Neutral) {
        (void)luban::subos::root_etc::ensure_machine_id(etc);
        (void)luban::subos::root_etc::ensure_localtime(etc);
    }
    request.system_env["LUBAN_KIND"] = "sandbox";
    request.system_env["LUBAN_PERSIST"] = r.persist.empty() ? std::string("all") : r.persist;
    if (r.argv.empty() && !r.detached) {
        const char* term = std::getenv("TERM");
        const char* no_color = std::getenv("NO_COLOR");
        request.system_env["PS1"] = luban::subos::root_etc::prompt("sandbox", request.system_env["LUBAN_PERSIST"],
                                                                   term ? term : "", no_color && *no_color);
    }
    request.hostname = luban::subos::root_etc::hostname(etc, name);
    if (policy.identity == pol::Identity::Neutral) {
        auto persona = luban::subos::persona::read_or_make(home, name);
        if (!persona) return failed_(sink, persona.error());
        request.hostname = persona->hostname;
        policy.tz = zone_(home, port, name, policy, *persona);
        std::error_code ec;
        if (fs::is_directory(etc, ec)) {
            const auto id = luban::platform::read_file(etc / "machine-id");
            if (!id || id->substr(0, id->find('\n')) != persona->machine_id)
                luban::platform::write_string_to_file((etc / "machine-id").string(), persona->machine_id + "\n");
        }
    }

    // The store closure the generation in effect was presented with, and the runtime it carries.
    auto plan = current_view_(scope_dir);
    if (!plan) return failed_(sink, std::format("{}: {}", name, plan.error()), std::format("luban upgrade {}", name));
    auto prepared = luban::subos::root_view::prepare(*plan);
    if (!prepared) return failed_(sink, prepared.error());
    struct Lifetime {
        std::shared_ptr<luban::subos::root_view::View> view;
        bool transferred { false };
        ~Lifetime() { if (view && !transferred) view->close(); }
    } lifetime{std::move(*prepared)};
    for (const auto& binding : lifetime.view->bindings())
        request.root_mounts.push_back({sp::MountKind::RoBind, binding.source.generic_string(), binding.destination.generic_string()});
    const auto runtime = rf::usr_of(scope_dir).parent_path() / std::string(rf::kRuntimeDir);
    if (std::error_code rec; fs::is_directory(runtime, rec))
        request.root_mounts.push_back({sp::MountKind::RoBind, runtime.generic_string(), (home_dir / "abi").generic_string()});

    // The backend, brought once when there is none.
    auto caps = luban::subos::caps::probe(home, luban::subos::Ports{});
    auto compiled = luban::subos::backend::compile(policy, home, caps, request);
    if (!compiled && compiled.error().missing.front().dimension == "backend" && !caps.bwrap) {
        if (port.terminal({"install", "xim:bwrap", "-y", "-q"}) == 0) {
            caps = luban::subos::caps::probe(home, luban::subos::Ports{});
            compiled = luban::subos::backend::compile(policy, home, caps, request);
        }
    }
    if (!compiled) {
        refused_(sink, compiled.error());
        return luban::subos::session::kExitSetup;
    }
    const auto& sb = *compiled;
    if (policy.preset != pol::Preset::Legacy && sink)
        for (const auto& d : sb.degraded)
            if (d.dimension != "audio")
                sink(notice(std::format("{} not in effect: {}", d.dimension, d.reason), d.fix));
    auto described = sb.describe();
    described.erase("argv");
    luban::journal::trace("spec", described.dump());
    const auto backend_name = std::string(sp::to_string(sb.backend));
    const auto digest = digest_(sb, request, policy);

    // One session per system: a running one is joined.
    if (auto live = luban::subos::session::find(home, name)) {
        if (live->digest != digest)
            return failed_(sink, std::format("'{}' is running with a different isolation; this call would not get "
                                             "what it asked for", name), std::format("luban stop {}", name));
        std::fflush(nullptr);
        auto joined = luban::subos::session::join(home, name, luban::subos::session::ExecRequest{
            .argv = sb.argv, .env = request.host_env, .tty = request.interactive, .shell = request.shell});
        if (joined.phase == "setup" && sink) sink(error(joined.error));
        return joined.exit_code;
    }

    // session-init is this home's xlings, read-only at a fixed path inside.
    auto launched = sb;
    auto client = client_mounts_(port.xlings(), *lifetime.view);
    if (!client) return failed_(sink, client.error(), "use a static release xlings");
    launched.mounts.insert(launched.mounts.end(), client->begin(), client->end());
    const bool brokered = sb.backend == sp::Backend::Bwrap || sb.backend == sp::Backend::Landlock;
    if (sb.backend == sp::Backend::Bwrap)
        launched.mounts.push_back({sp::MountKind::Bind, home.broker_name(name).string(),
                                   std::string(luban::subos::broker::kNameInside)});
    launched.argv = {std::string(kSessionInitPath), "__session-init"};
    if (!r.detached) {
        launched.argv.push_back("--");
        launched.argv.insert(launched.argv.end(), sb.argv.begin(), sb.argv.end());
    }
    const auto argv = luban::subos::backend::launch_argv(launched, port.xlings().string());
    std::vector<std::string> pass(pol::kBaseEnvPass.begin(), pol::kBaseEnvPass.end());
    pass.insert(pass.end(), policy.env_pass.begin(), policy.env_pass.end());
    std::fflush(nullptr);
    const int rc = luban::subos::session::host(home, luban::subos::session::Launch{
        .instance = name,
        .argv = argv,
        .env = luban::subos::backend::provider::process_env(sb, request.host_env),
        .backend = backend_name,
        .digest = digest,
        .spec = sb.describe(),
        .audit_required = policy.preset == pol::Preset::Locked,
        .exec_env = sb.env,
        .env_pass = std::move(pass),
        .default_cwd = sb.cwd.string(),
        .ttl = r.ttl,
        .detached = r.detached,
        .persist = r.persist.empty() ? std::string("all") : r.persist,
        .timeout = r.timeout,
        .pasta = sb.net_nat ? luban::subos::backend::provider::pasta_args(sb, luban::subos::door::user_ids())
                            : std::vector<std::string>{},
        .proxy_url = sb.net_proxy ? sb.proxy_url : std::string{},
        .trace_net = (sb.net_nat || sb.net_proxy) &&
                     (policy.observe == pol::Observe::Standard || policy.observe == pol::Observe::Full),
        .broker_policy = brokered ? std::optional(policy) : std::nullopt,
        .broker_exe = {port.xlings().string()},
        .broker_env = broker_env_(request.host_env, home_dir, name),
        .trace_exec = policy.observe == pol::Observe::Full && sb.backend == sp::Backend::Bwrap,
        .rw_paths = rw_sources_(policy),
        .refresh_root = [view = lifetime.view, scope_dir](std::span<const int, 3> target) {
            return refresh_(*view, scope_dir, target);
        },
        .finalize_root = [view = lifetime.view] { view->close(); },
        .root_view = r.detached ? lifetime.view->state() : nlohmann::json(),
    });
    if (r.detached && rc == 0) lifetime.transferred = true;
    return rc;
}

bool stop(const fs::path& home, std::string_view name) {
    return luban::subos::session::stop(HomeView{home}, name);
}

int supervise_detached(const fs::path& home_dir) {
    const HomeView home{home_dir};
    return luban::subos::session::supervise_started(home, [&](luban::subos::session::Launch& launch)
                                                              -> std::expected<void, std::string> {
        if (launch.root_view.is_null()) return {};
        auto view = luban::subos::root_view::adopt(launch.root_view);
        if (!view) return std::unexpected(view.error());
        const auto scope_dir = home.instance(launch.instance);
        launch.refresh_root = [view = *view, scope_dir](std::span<const int, 3> target) {
            return refresh_(*view, scope_dir, target);
        };
        launch.finalize_root = [view = *view] { view->close(); };
        return {};
    });
}

}  // namespace luban::service::session

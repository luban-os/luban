module luban.service.root;

import std;
import nlohmann.json;
import luban.platform;
import luban.subos.home_view;
import luban.subos.roles;
import luban.subos.root;
import luban.subos.rootfs;
import luban.subos.root_etc;
import luban.subos.root_view;
import luban.subos.library_cache;
import luban.journal;
import luban.subos.boot;
import luban.subos.root_check;
import luban.subos.door;

namespace luban::service::root {

namespace rf = luban::subos::rootfs;

namespace {

std::expected<nlohmann::json, std::string> read_table_(const fs::path& file) {
    auto text = luban::platform::read_file(file);
    if (!text) return std::unexpected(std::format("{}: cannot be read: {}", file.string(), text.error().message()));
    auto j = nlohmann::json::parse(*text, nullptr, false);
    if (!j.is_object()) return std::unexpected(file.string() + ": is not a content table");
    if (j.value("schema", 0) != 1)
        return std::unexpected(std::format("{}: content table schema {} is not one this luban reads (1); "
                                           "update luban (xlings install luban)", file.string(), j.value("schema", 0)));
    return j;
}

// The library cache of a root that has ldconfig: generated inside the root, with what the table's
// view makes visible there.
std::expected<void, std::string> refresh_cache_(const fs::path& home, std::string_view name, const fs::path& tree,
                                                const nlohmann::json& table) {
    if (tree == "/") {
        auto r = luban::subos::library_cache::refresh(tree, {home}, name);
        if (!r) return std::unexpected(r.error());
        return {};
    }
    std::error_code ec;
    if (!fs::exists(rf::presented_usr(tree) / "bin/ldconfig", ec)) {
        if (ec) return std::unexpected("cannot inspect root ldconfig: " + ec.message());
        return {};
    }
    const auto view_plan = table.find("view");
    if (view_plan == table.end()) return std::unexpected("the content table of a root has no `view`");
    auto view = luban::subos::root_view::prepare(*view_plan);
    if (!view) return std::unexpected(view.error());
    auto r = luban::subos::library_cache::refresh(tree, {home}, name, (*view)->bindings());
    (*view)->close();
    if (!r) return std::unexpected(r.error());
    return {};
}

}  // namespace

std::expected<Presented, std::string> present(const fs::path& scope_dir) {
    const auto name = scope_dir.filename().string();
    const auto home = scope_dir.parent_path().parent_path();
    if (luban::subos::HomeView{home}.instance(name) != scope_dir)
        return std::unexpected(scope_dir.string() + " is not an instance directory of a home");
    auto kind = luban::subos::root::read_kind(home, name);
    if (!kind) return std::unexpected(kind.error());
    if (*kind != luban::subos::roles::Kind::Rootfs) return Presented{};
    if (auto role = luban::subos::root::read_role(home, name); !role) return std::unexpected(role.error());

    auto table = read_table_(scope_dir / "content" / "next.json");
    if (!table) return std::unexpected(table.error());
    auto links = rf::inputs_from_json(table->value("links", nlohmann::json()));
    if (!links) return std::unexpected(links.error());

    Presented out;
    const auto plan = rf::plan(*links);
    out.conflicts = plan.conflicts.size();
    const auto before = rf::current(scope_dir);
    auto gen = rf::commit(scope_dir, plan, "workspace change");
    if (!gen) return std::unexpected(gen.error());
    out.generation = *gen;
    out.changed = !before || *before != *gen;
    // Which content generation it was made from: what a rollback restores.
    try {
        const auto record = scope_dir / "generations" / std::format("{}.content.json", *gen);
        fs::create_directories(record.parent_path());
        luban::platform::write_file_atomic(record.string(),
            nlohmann::json{{"content", table->value("generation", 0)}}.dump() + "\n");
    } catch (const std::exception& e) {
        return std::unexpected(std::format("generation {}: its content record: {}", *gen, e.what()));
    }

    const auto failed = [&](std::string error) -> std::expected<Presented, std::string> {
        if (before && out.changed)
            if (auto restored = rf::switch_to(scope_dir, *before, rf::Flush::Durable, rf::Verify::Tree); !restored)
                error += "; cannot restore prior generation: " + restored.error();
        return std::unexpected(std::move(error));
    };
    try {
        const auto tree = luban::subos::root::tree_of(home, name);
        if (tree != "/") {
            if (auto laid = rf::lay_out(tree, rf::usr_of(scope_dir), home); !laid) return failed(laid.error());
        } else if (out.changed) {
            // The running machine's /usr is the generation mounted: the new one is mounted over it,
            // so what starts from now on sees it.
            if (auto mounted = rf::mount_usr("/", scope_dir); !mounted) return failed("its /usr: " + mounted.error());
        }
        const auto etc = tree / "etc";
        const auto where = [&](const std::string& e) { return "machine /etc " + etc.string() + ": " + e; };
        if (auto r = luban::subos::root_etc::fill_machine_etc(etc, scope_dir); !r) return failed(where(r.error()));
        if (auto r = luban::subos::root_etc::apply_sysusers(etc, rf::usr_of(scope_dir)); !r) return failed(where(r.error()));
        if (auto r = luban::subos::root_etc::ensure_prompt_script(etc); !r) return failed(where(r.error()));
        if (auto r = luban::subos::root_etc::ensure_user_layer_scripts(etc); !r) return failed(where(r.error()));
        if (auto r = luban::subos::root_etc::ensure_sudoers(etc); !r) return failed(where(r.error()));
        if (auto r = luban::subos::root_etc::ensure_machine_id(etc); !r) return failed(where(r.error()));
        if (auto r = refresh_cache_(home, name, tree, *table); !r) return failed(r.error());
    } catch (const std::exception& error) {
        return failed(error.what());
    }
    // Retention (design part 3 §7.1): the newest generations besides the current one; the records
    // of those not kept go with them. What only the pruned ones held, the content owner releases.
    if (out.changed && !rf::prune(scope_dir, rf::kKeepGenerations).empty()) {
        std::error_code ec;
        const auto kept = rf::generations(scope_dir);
        for (const auto& entry : fs::directory_iterator(scope_dir / "generations", ec)) {
            const auto file = entry.path().filename().string();
            if (!file.ends_with(".content.json") && !file.ends_with(".workspace.json")) continue;
            int n = 0;
            std::from_chars(file.data(), file.data() + file.size(), n);
            if (std::ranges::find(kept, n) == kept.end()) fs::remove(entry.path(), ec);
        }
    }
    return out;
}

nlohmann::json generations(const fs::path& scope_dir) {
    nlohmann::json rows = nlohmann::json::array();
    const auto now = rf::current(scope_dir);
    for (const int k : rf::generations(scope_dir)) {
        auto g = rf::info(scope_dir, k);
        rows.push_back({{"generation", k}, {"current", now && *now == k}, {"created", g ? g->created : ""},
                        {"reason", g ? g->reason : ""}, {"links", g ? g->links : 0}});
    }
    return rows;
}

std::expected<RolledBack, std::string> rollback(const fs::path& scope_dir, std::optional<int> to, const Restore& restore) {
    const auto name = scope_dir.filename().string();
    const auto home = scope_dir.parent_path().parent_path();
    auto kind = luban::subos::root::read_kind(home, name);
    if (!kind) return std::unexpected(kind.error());
    if (*kind != luban::subos::roles::Kind::Rootfs) return std::unexpected(std::format("'{}' is not a root", name));
    auto role = luban::subos::root::read_role(home, name);
    if (!role) return std::unexpected(role.error());
    if (const auto v = luban::subos::roles::check(luban::subos::roles::Op::Rollback, *kind, *role, name); !v.allowed)
        return std::unexpected(std::format("cannot roll back '{}': {}", name, v.reason));
    const auto gens = rf::generations(scope_dir);
    const auto now = rf::current(scope_dir);
    if (!to) {
        auto it = now ? std::ranges::find(gens, *now) : gens.end();
        if (it == gens.end() || it == gens.begin()) return std::unexpected(std::format("'{}' has no earlier generation", name));
        to = *std::prev(it);
    }
    if (auto sw = rf::switch_to(scope_dir, *to); !sw) return std::unexpected(sw.error());
    const auto back = [&](std::string error) -> std::expected<RolledBack, std::string> {
        if (now)
            if (auto restored = rf::switch_to(scope_dir, *now, rf::Flush::Durable, rf::Verify::Tree); !restored)
                error += "; cannot restore prior generation: " + restored.error();
        return std::unexpected(std::move(error));
    };
    // Its packages too, or the next change rebuilds the root from today's: the content generation it
    // was presented from, else (made before content tables) the generation's own record.
    std::vector<std::string> words;
    const auto record = scope_dir / "generations" / std::format("{}.content.json", *to);
    nlohmann::json content;
    if (auto text = luban::platform::read_file(record)) content = nlohmann::json::parse(*text, nullptr, false);
    if (content.is_object() && content.value("content", 0) > 0)
        words = {"--content", std::to_string(content.value("content", 0))};
    else
        words = {"--record", std::to_string(*to)};
    if (const int rc = restore(words); rc != 0)
        return back(std::format("the packages of generation {} were not restored (exit {})", *to, rc));
    try {
        const auto tree = luban::subos::root::tree_of(home, name);
        const auto table = content.is_object() && content.value("content", 0) > 0
            ? read_table_(scope_dir / "content" / std::format("{}.json", content.value("content", 0)))
            : std::expected<nlohmann::json, std::string>(nlohmann::json::object());
        if (!table) return back(table.error());
        if (table->contains("view"))
            if (auto r = refresh_cache_(home, name, tree, *table); !r) return back(r.error());
    } catch (const std::exception& error) {
        return back(error.what());
    }
    luban::journal::append(luban::subos::HomeView{home}.logs_dir(name) / "events.ndjson", luban::journal::Event{
        .kind = luban::journal::Kind::Lifecycle,
        .fields = {{"event", "rollback"}, {"instance", name}, {"from", now ? *now : 0}, {"to", *to}}});
    return RolledBack{.from = now ? *now : 0, .to = *to};
}

std::expected<nlohmann::json, std::string> boot(const fs::path& home, const Boot& request) {
    namespace bt = luban::subos::boot;
    const auto file = luban::subos::HomeView{home}.boot_file();
    auto cfg = bt::load(file);
    if (!cfg) return std::unexpected(cfg.error());
    if (request.mark_good) {
        if (auto s = bt::save(file, bt::mark_good(*cfg)); !s) return std::unexpected(s.error());
        return bt::to_json(bt::mark_good(*cfg));
    }
    if (request.name.empty()) return bt::to_json(*cfg);
    const auto& name = request.name;
    std::error_code ec;
    if (!fs::is_directory(luban::subos::HomeView{home}.instance(name), ec))
        return std::unexpected(std::format("no system named '{}'", name));
    auto kind = luban::subos::root::read_kind(home, name);
    if (!kind) return std::unexpected(kind.error());
    auto role = luban::subos::root::read_role(home, name);
    if (!role) return std::unexpected(role.error());
    if (const auto v = luban::subos::roles::check(luban::subos::roles::Op::Boot, *kind, *role, name); !v.allowed)
        return std::unexpected(std::format("cannot boot '{}': {}", name, v.reason));
    // --now (part 2 §8.1): / handed to it without restarting the kernel. Only an init that re-execs
    // stage-0 can (busybox init with a `::restart:` entry naming /usr/bin/luban-init, or xlings-init
    // in luban-tiny 0.1.0), on the machine this home is the root of; anything else would leave the
    // running processes on one system and new ones on another: refused, and a reboot does it.
    if (request.now) {
        const auto host = luban::subos::root::read_running_host(home).value_or(std::nullopt);
        const auto init = fs::read_symlink("/proc/1/exe", ec).filename().string();
        const auto inittab = luban::platform::read_file("/etc/inittab").value_or(std::string{});
        const bool restartable = host && init == "busybox"
            && (inittab.find("::restart:/usr/bin/luban-init") != std::string::npos
                || inittab.find("::restart:/usr/bin/xlings-init") != std::string::npos);
        if (!restartable)
            return std::unexpected(!host ? std::string("this home is not the root of the running machine")
                                         : std::string("this machine's init cannot hand / to another system without a reboot"));
        cfg->once = name;
        if (auto s = bt::save(file, *cfg); !s) return std::unexpected(s.error());
        if (auto why = luban::subos::door::restart_user_space()) return std::unexpected(*why);
        return bt::to_json(*cfg);
    }
    if (request.once) cfg->once = name;
    else if (request.fallback) cfg->fallback = name;
    else { cfg->default_entry = name; cfg->tries[name] = bt::kTries; }
    if (auto s = bt::save(file, *cfg); !s) return std::unexpected(s.error());
    luban::journal::append(luban::subos::HomeView{home}.logs_dir(name) / "events.ndjson", luban::journal::Event{
        .kind = luban::journal::Kind::Lifecycle,
        .fields = {{"event", "boot-entry"}, {"instance", name},
                   {"as", request.once ? "once" : request.fallback ? "fallback" : "default"}}});
    return bt::to_json(*cfg);
}

std::expected<CheckResult, std::string> check_here(bool fast, bool index_readable) {
    namespace rc = luban::subos::root_check;
    const auto env = [](const char* name) { const char* v = std::getenv(name); return std::string(v ? v : ""); };
    if (std::error_code ec; env("XLINGS_ROOT_INSTANCE").empty() && !fs::exists("/etc/xlings/usr", ec))
        return std::unexpected("this is not a Luban system");
    auto report = rc::check("/", fast ? rc::Depth::Fast : rc::Depth::Full, {.term = env("TERM")});
    // Its users read the system's package index (design 2026-10-20 §4).
    if (!fast) {
        rc::Item item{.id = "package-index", .what = "its package index can be read (its users' too)"};
        item.ok = index_readable;
        if (!item.ok) item.detail = "xlings update fetches it again";
        report.items.push_back(std::move(item));
    }
    CheckResult out{.report = rc::to_json(report), .ok = report.ok()};
    for (const auto& item : report.items) {
        const auto mark = item.ok ? "✓" : item.critical ? "✗" : "!";
        out.lines.push_back(std::format("{} {}{}", mark, item.what, item.ok || item.detail.empty() ? std::string{} : " -- " + item.detail));
    }
    out.lines.push_back(report.ok() ? std::format("usable ({} of {} passed)", report.items.size() - report.failed(), report.items.size())
                                    : "not usable: a critical item failed");
    return out;
}

}  // namespace luban::service::root

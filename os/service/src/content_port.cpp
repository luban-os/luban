module luban.service.content_port;

import std;
import nlohmann.json;

namespace luban::service {

std::expected<void, std::string> XlingsContent::restore(const luban::subos::service::Scope& scope,
                                                        const luban::subos::service::RestoreFrom& from) {
    const bool content = from.source == luban::subos::service::RestoreFrom::Source::Content;
    const int rc = port_.capability("scope_restore",
                                    nlohmann::json{{"name", scope.name},
                                                   {"source", content ? "content" : "record"},
                                                   {"generation", from.generation}},
                                    sink_);
    if (rc != 0) return std::unexpected(std::format("xlings could not restore '{}' (exit {})", scope.name, rc));
    return {};
}

}  // namespace luban::service

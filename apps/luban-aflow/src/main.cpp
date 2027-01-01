// luban-aflow: the engine of an action flow. The run it is in was made for one: what to run it asks luban for, and says how it ended.
import std;
import luban.aflow.engine;
import luban.ipc.client;

int main() {
    using namespace luban;
    auto outside = Outside::of_this_run();
    if (!outside) return std::println(std::cerr, "luban-aflow is started by `luban aflow`"), 2;
    if (!*outside) return say("there is nothing to run", outside->error()), 2;
    const auto given = (*outside)->ask("flow-text");
    if (!given) return say("there is nothing to run", given.error()), 2;
    const auto ended = flow::run({.text = given->at("text").get<std::string>(), .args = given->at("args").dump(), .verbs = given->at("verbs").get<std::vector<std::string>>(), .bytes = given->at("bytes").get<std::uint64_t>(),
                                  .prints = [&](const std::string& line) { static_cast<void>((*outside)->ask("flow-print", {{"line", line}})); }},
                                 [&](const std::string& verb, const std::string& what) {
                                     auto with    = read_json(what);
                                     with["verb"] = verb;
                                     auto said    = (*outside)->wait("flow-ask", with);
                                     if (!said) said = Json{{"status", 1}, {"said", {{"code", "refused"}, {"why", to_json(said.error())}}}};
                                     return said->dump(-1, ' ', false, Json::error_handler_t::replace);
                                 });
    Json end {{"exitCode", ended.status}};
    if (!ended.result.empty()) end["result"] = read_json(ended.result);
    if (!ended.error.empty()) end["error"] = read_json(ended.error);
    static_cast<void>((*outside)->ask("flow-end", end));
    return ended.status;
}

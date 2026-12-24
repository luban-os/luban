// luban.home.terms: what every part of luban calls the number of a run, a text of JSON, and the reasons why something is
// not done.
export module luban.home.terms;

import std;
export import nlohmann.json;
export import luban.subos.core.environment;

export namespace luban {

using Json     = nlohmann::json;
using RunId    = std::uint64_t;
using Problems = std::vector<subos::Problem>;

// A text of JSON; discarded where it does not read, or nests deeper than anything that is written here: what is made of it
// is copied and written by functions that call themselves, and any program in a run may send one.
Json read_json(std::string_view text);

}  // namespace luban

module :private;

namespace luban {

Json read_json(std::string_view text) {
    constexpr int kDeep = 64;
    bool deeper = false;
    auto out = Json::parse(text, [&](int depth, Json::parse_event_t, Json&) { return !(deeper = deeper || depth > kDeep); }, false);
    return deeper ? Json(Json::value_t::discarded) : out;
}

}  // namespace luban

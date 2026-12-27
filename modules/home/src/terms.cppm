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

// Counted before it is read: the parser's own way to be asked at each level looks through all that is around it each time, and is
// slow for a list of thousands.
Json read_json(std::string_view text) {
    constexpr int kDeep = 64;
    int  depth  = 0;
    bool quoted = false;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (quoted) {
            if (c == '\\') ++i;
            else if (c == '"') quoted = false;
        }
        else if (c == '"') quoted = true;
        else if (c == '[' || c == '{') {
            if (++depth > kDeep) return Json(Json::value_t::discarded);
        }
        else if (c == ']' || c == '}') --depth;
    }
    return Json::parse(text, nullptr, false);
}

}  // namespace luban

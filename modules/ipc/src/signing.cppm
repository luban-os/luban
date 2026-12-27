// luban.ipc.signing: what another program of luban's signs as a subject of this system. The keys are with the manager of runs
// (luban.service.runs.keys), and what is asked for is the signature of a text.
export module luban.ipc.signing;

import std;
export import luban.ipc.client;
export import luban.oself;

export namespace luban {

// Where the key of a subject is not here, or cannot be had now, what it signs is empty.
oself::Signer signer_of(xbus::Node& node, const Home& home, std::string_view subject);

}  // namespace luban

module :private;

namespace luban {

oself::Signer signer_of(xbus::Node& node, const Home& home, std::string_view subject) {
    return {.key = {}, .sign = [&node, home, subject = std::string{subject}](std::string_view text) {
        return ask_service(node, home, "runs", "sign", {{"subject", subject}, {"text", text}}).transform([](const Json& said) { return said.value("signature", std::string{}); }).value_or(std::string{});
    }};
}

}  // namespace luban

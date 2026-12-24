// The content port of the SubOS service (opensubos §6.1, interface A; xlings design 2026-12-14 D93) as
// this luban reaches it: what the service asks of the package manager is a capability of the xlings
// luban drives, its events the service's events. The same port is implemented in process by xlings
// itself for its own verbs; one conformance suite holds the two to the same behaviour.
export module luban.service.content_port;

import std;
import luban.subos.service.content;
import luban.service.events;
import luban.service.port;

export namespace luban::service {

class XlingsContent final : public luban::subos::service::ContentPort {
public:
    XlingsContent(Port port, Sink sink) : port_(std::move(port)), sink_(std::move(sink)) {}

    std::expected<void, std::string> restore(const luban::subos::service::Scope& scope,
                                             const luban::subos::service::RestoreFrom& from) override;

private:
    Port port_;
    Sink sink_;
};

}  // namespace luban::service

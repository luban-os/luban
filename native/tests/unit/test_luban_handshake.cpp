// The handshake with the xlings luban drives (CAPS-HANDSHAKE): what xlings provides, in opencaps'
// words, against what luban needs; an xlings that answers only its protocol is read as the
// provisions that protocol had. An unmet need names the side to upgrade.
import luban.testkit;
import std;
import luban.service.port;

import mcpplibs.mtest;

using namespace mcpplibs::mtest;
namespace tk = luban::testkit;
namespace fs = std::filesystem;

namespace {

// A program that answers `interface --version` with `answer`.
fs::path fake_xlings(const tk::Home& home, std::string_view name, std::string_view answer) {
    const auto file = home.dir() / name;
    tk::write_file(file, std::format("#!/bin/sh\ncat <<'X'\n{}\nX\n", answer));
    fs::permissions(file, fs::perms::owner_all);
    return file;
}

}  // namespace

UTest LubanHandshake__XlingsProvisionsMeetLubansNeeds{"LubanHandshake.XlingsProvisionsMeetLubansNeeds", tag{"luban"}, tag{"area:luban"}, clause{"CAPS-HANDSHAKE"}, only{mcpplibs::mtest::platform::linux, mcpplibs::mtest::platform::macos}, [] {
    auto home = tk::Home::isolated("handshake");
    const auto now = fake_xlings(home, "now", R"({"protocol_version":"1.21","provides":["xlings-interface=2","presenter=1"],"needs":[]})");
    expect(!static_cast<bool>(luban::service::Port(now).handshake().has_value()));
    // A released xlings that says only its protocol: 1.9 and later is interface A.
    const auto released = fake_xlings(home, "released", R"({"protocol_version":"1.20"})");
    expect(!static_cast<bool>(luban::service::Port(released).handshake().has_value()));
    // Older than that, or providing nothing luban needs: xlings is the side to upgrade.
    const auto old = fake_xlings(home, "old", R"({"protocol_version":"1.8"})");
    const auto behind = luban::service::Port(old).handshake();
    expect(fatal(static_cast<bool>(behind.has_value())));
    expect(ne(behind->find("xlings self update"), std::string::npos)) << *behind;
    const auto other = fake_xlings(home, "other", R"({"protocol_version":"1.21","provides":["presenter=1"]})");
    const auto lacking = luban::service::Port(other).handshake();
    expect(fatal(static_cast<bool>(lacking.has_value())));
    expect(ne(lacking->find("xlings-interface"), std::string::npos)) << *lacking;
}};

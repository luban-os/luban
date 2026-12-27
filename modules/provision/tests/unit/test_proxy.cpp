// What programs ask of a proxy, and which proxy a person's programs are told of: text in, data out.
import std;
import luban.provision.proxy;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban;

namespace {
using Words = std::vector<std::string>;

std::string asks(std::string_view head) {
    const auto w = read_request_head(head);
    return w ? std::format("{} {} {}", w->tunnel ? "tunnel" : "request", w->name, w->port) : std::to_string(w.error());
}
}  // namespace

UTest Proxy__ARequestSaysWhichHostItWants{"Proxy.ARequestSaysWhichHostItWants", tag{"run"}, clause{"RUN-NETWORK"}, [] {
    expect(eq(asks("CONNECT Example.org:443 HTTP/1.1\r\n\r\n"), "tunnel example.org 443"));
    expect(eq(asks("CONNECT [::1]:22 HTTP/1.1\r\n\r\n"), "tunnel ::1 22"));
    expect(eq(asks("GET http://example.org HTTP/1.1\r\n\r\n"), "request example.org 80"));
    expect(eq(asks("GET HTTP://example.org.:8080/a?b HTTP/1.0\r\n\r\n"), "request example.org 8080"));
    for (const auto wrong : {"", "GET / HTTP/1.1\r\n\r\n", "CONNECT example.org HTTP/1.1\r\n\r\n", "CONNECT :443 HTTP/1.1\r\n\r\n", "CONNECT a:0 HTTP/1.1\r\n\r\n",
                             "CONNECT a:99999 HTTP/1.1\r\n\r\n", "CONNECT a:4x HTTP/1.1\r\n\r\n", "GET http://me@example.org/ HTTP/1.1\r\n\r\n", "GET ftp://a/ HTTP/1.1\r\n\r\n",
                             "CONNECT [::1:22 HTTP/1.1\r\n\r\n", "nonsense"})
        expect(eq(asks(wrong), "400")) << wrong;
}};

// What is judged by its end and connected to by its beginning would be two hosts: a name has none but its own signs.
UTest Proxy__AHostIsOneName{"Proxy.AHostIsOneName", tag{"run"}, clause{"RUN-NETWORK"}, [] {
    using namespace std::string_literals;
    for (const auto& one : {"example.org"s, "a-b.c_d.1"s, "127.0.0.1"s, "::1"s, "fe80::a:1"s, "x"s, std::string(253, 'a')}) expect(names_a_host(one)) << one;
    for (const auto& none : {""s, "evil\0.example.org"s, "evil .example.org"s, "evil\n.example.org"s, "evil\r\n.example.org"s, "evil\x1b[2J.example.org"s, "evil\xc3\xa9.org"s, "evil/x.org"s,
                             "evil:80.example.org"s, "1.2.3.4:80.de"s, "me@example.org"s, "*.example.org"s, "a,b"s, "a%b"s, std::string(254, 'a')})
        expect(!names_a_host(none)) << none;
    for (const auto& between : {"\0"s, "\n"s, "\r"s, "\t"s, "\x1b"s, "\xc3\xa9"s, " "s}) {
        expect(eq(asks("CONNECT evil" + between + ".example.org:443 HTTP/1.1\r\n\r\n"), "400"));
        expect(eq(asks("GET http://evil" + between + ".example.org/ HTTP/1.1\r\n\r\n"), "400"));
    }
}};

UTest Proxy__WhatGoesOnIsOneRequestOfItsHosts{"Proxy.WhatGoesOnIsOneRequestOfItsHosts", tag{"run"}, clause{"RUN-NETWORK"}, [] {
    const auto w = read_request_head("POST http://example.org/a?b=c HTTP/1.1\r\nHost: example.org\r\nProxy-Authorization: secret\r\nConnection: keep-alive\r\n"
                                     "Proxy-Connection: keep-alive\r\nContent-Length: 3\r\n\r\n");
    expect(fatal(w.has_value()));
    expect(eq(w->first, "POST /a?b=c HTTP/1.1\r\nHost: example.org\r\nContent-Length: 3\r\nConnection: close\r\n\r\n"));
    expect(eq(read_request_head("GET http://example.org?q HTTP/1.1\r\n\r\n")->first, "GET /?q HTTP/1.1\r\nConnection: close\r\n\r\n"));
    expect(eq(read_request_head("CONNECT a:1 HTTP/1.1\r\n\r\n")->first, ""));
}};

UTest Proxy__AnyBytesHaveAnAnswer{"Proxy.AnyBytesHaveAnAnswer", tag{"run"}, clause{"RUN-NETWORK"}, [] {
    std::mt19937 random {20261224};
    constexpr std::string_view parts[] = {"CONNECT ", "GET ", "http://", "a", ":", "443", "[", "]", " ", "HTTP/1.1", "\r\n", "\r\n\r\n", "/", "?", "@", {"\0", 1}, "Connection", "\xff"};
    for (int round = 0; round < 50'000; ++round) {
        std::string head;
        for (auto n = random() % 9; n > 0; --n) head += parts[random() % std::size(parts)];
        if (const auto w = read_request_head(head); w) expect(names_a_host(w->name) && w->port != 0);
    }
}};

UTest Proxy__AHostIsNamedByItselfOrFromAbove{"Proxy.AHostIsNamedByItselfOrFromAbove", tag{"run"}, clause{"RUN-NETWORK"}, [] {
    const Words hosts {"example.org", "*.github.com"};
    for (const auto yes : {"example.org", "api.github.com", "a.b.github.com"}) expect(named(hosts, yes)) << yes;
    for (const auto no : {"github.com", "evilgithub.com", "www.example.org", "example.org.evil", "", "127.0.0.1"}) expect(!named(hosts, no)) << no;
}};

UTest Proxy__TheProxyIsThePersons{"Proxy.TheProxyIsThePersons", tag{"run"}, clause{"RUN-NETWORK"}, [] {
    const Proxies one{.https = "http://one:1", .http = {}, .all = "http://all:3", .none = "localhost"};
    expect(proxies_of(with_proxies({"PATH=/bin", "http_proxy=http://of-another:9", "HTTPS_PROXY=http://of-another:9"}, one)) == one);
    const auto p = proxies_of({"HTTPS_PROXY=http://one:1", "http_proxy=http://two:2", "ALL_PROXY=http://all:3", "no_proxy=localhost, .inside.test,10.0.0.1", "PATH=/bin"});
    expect(eq(proxy_for(p, "example.org", true), "http://one:1") && eq(proxy_for(p, "example.org", false), "http://two:2"));
    expect(eq(proxy_for(p, "a.inside.test", true), "") && eq(proxy_for(p, "inside.test", true), "") && eq(proxy_for(p, "10.0.0.1", true), ""));
    expect(eq(proxy_for(p, "notinside.test", true), "http://one:1"));
    expect(eq(proxy_for({.all = "http://all:3"}, "a", true), "http://all:3") && eq(proxy_for({}, "a", true), "") && eq(proxy_for({.all = "x", .none = "*"}, "a", true), ""));
    const auto led = led_to({"HTTPS_PROXY=http://one:1", "no_proxy=x", "PATH=/bin"}, 4242);
    expect(std::ranges::contains(led, "PATH=/bin") && std::ranges::contains(led, "https_proxy=http://127.0.0.1:4242") && std::ranges::contains(led, "NO_PROXY=localhost,127.0.0.1,::1"));
    expect(std::ranges::none_of(led, [](const auto& v) { return v.contains("one:1") || v == "no_proxy=x"; }));
}};

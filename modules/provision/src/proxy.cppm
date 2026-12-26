// luban.provision.proxy: what a program asks of an HTTP proxy, as data: the host it wants, and what goes on to it
// (RFC 9110 9.3.6 for a tunnel, RFC 9112 3.2.2 for a request that names its host). Nothing is connected here.
export module luban.provision.proxy;

import std;

export namespace luban {

struct Wanted_host {
    std::string   name;             // in small letters; an address without its brackets
    std::uint16_t port { 0 };
    bool          tunnel { false };
    std::string   first;            // what the host is sent first; of a tunnel nothing
};

// The longest head of a request that is read.
inline constexpr std::size_t kLongestHead = 64 * 1024;

// Whether that can be what a host is called: a name's letters, digits, `-`, `_` and `.`, or an address of IPv6, which has no
// dot. What holds anything else is judged, written down and connected to nowhere: each who read it could take another
// part of it for the host.
bool names_a_host(std::string_view text);

// A request's head, with the empty line at its end; else the status it is answered with.
std::expected<Wanted_host, int> read_request_head(std::string_view head);

// Whether a host is one of those named: `example.org`, below `*.example.org`, or any for `*`.
bool named(const std::vector<std::string>& hosts, std::string_view host);

// The answer to a request that goes nowhere, with a line for a person.
std::string answer_to(int status, std::string_view why);

// The proxies a person's programs are told of, by the variables that tell them.
struct Proxies {
    std::string https, http, all;
    std::string none;    // the hosts reached without one
    bool operator==(const Proxies&) const = default;
};
Proxies proxies_of(const std::vector<std::string>& variables);
// The one for a host; empty: it is reached itself.
std::string proxy_for(const Proxies& proxies, std::string_view host, bool tunnel);

std::vector<std::string> without_proxies(std::vector<std::string> variables);
// With those that tell of these proxies, and of no other.
std::vector<std::string> with_proxies(std::vector<std::string> variables, const Proxies& proxies);
// With those that lead a program to the proxy at `port` of its own loopback, and no other proxy's.
std::vector<std::string> led_to(std::vector<std::string> variables, std::uint16_t port);

}  // namespace luban

module :private;

namespace luban {

namespace {

std::string small(std::string_view text) {
    return text | std::views::transform([](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : c; }) | std::ranges::to<std::string>();
}

// `host`, `host:port`, `[address]:port`.
std::optional<std::pair<std::string, std::uint16_t>> authority(std::string_view text, std::uint16_t otherwise) {
    std::string_view name = text, port;
    if (text.starts_with('[')) {
        const auto end = text.find(']');
        if (end == text.npos) return std::nullopt;
        name = text.substr(1, end - 1);
        port = text.substr(end + 1);
        if (!port.empty() && port.front() != ':') return std::nullopt;
        if (!port.empty()) port.remove_prefix(1);
    } else if (const auto colon = text.rfind(':'); colon != text.npos) {
        name = text.substr(0, colon);
        port = text.substr(colon + 1);
    }
    if (!names_a_host(name)) return std::nullopt;
    std::uint16_t number = otherwise;
    if (!port.empty()) {
        const auto [end, wrong] = std::from_chars(port.data(), port.data() + port.size(), number);
        if (wrong != std::errc{} || end != port.data() + port.size()) return std::nullopt;
    }
    if (number == 0) return std::nullopt;
    // A name may be written with the root's dot at its end.
    auto host = small(name);
    if (host.size() > 1 && host.ends_with('.')) host.pop_back();
    return std::pair{std::move(host), number};
}

}  // namespace

bool names_a_host(std::string_view text) {
    const auto digit         = [](char c) { return c >= '0' && c <= '9'; };
    const auto of_a_name     = [&](char c) { return digit(c) || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '-' || c == '_' || c == '.'; };
    const auto of_an_address = [&](char c) { return digit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F') || c == ':'; };
    return !text.empty() && text.size() <= 253 && (std::ranges::all_of(text, of_a_name) || std::ranges::all_of(text, of_an_address));
}

std::expected<Wanted_host, int> read_request_head(std::string_view head) {
    const auto line = head.substr(0, head.find("\r\n"));
    const auto one = line.find(' '), two = line.rfind(' ');
    if (one == line.npos || two == one || !line.substr(two + 1).starts_with("HTTP/1.")) return std::unexpected(400);
    const auto method = line.substr(0, one), target = line.substr(one + 1, two - one - 1);
    if (method == "CONNECT") {
        const auto to = authority(target, 0);
        if (!to) return std::unexpected(400);
        return Wanted_host{to->first, to->second, true, {}};
    }
    constexpr std::string_view scheme = "http://";
    if (small(target.substr(0, scheme.size())) != scheme) return std::unexpected(400);
    const auto rest = target.substr(scheme.size());
    const auto end  = std::min(rest.find_first_of("/?"), rest.size());
    const auto to   = authority(rest.substr(0, end), 80);
    if (!to) return std::unexpected(400);
    Wanted_host out {to->first, to->second, false, {}};
    out.first = std::format("{} {}{} {}\r\n", method, end < rest.size() && rest[end] == '/' ? "" : "/", rest.substr(end), line.substr(two + 1));
    // One request goes over one connection: the next may be for another host.
    for (auto from = line.size() + 2; from < head.size();) {
        const auto field = head.substr(from, std::min(head.find("\r\n", from), head.size()) - from);
        from += field.size() + 2;
        if (field.empty()) break;
        const auto name = small(field.substr(0, field.find(':')));
        if (name == "connection" || name.starts_with("proxy-")) continue;
        out.first += std::format("{}\r\n", field);
    }
    out.first += "Connection: close\r\n\r\n";
    return out;
}

bool named(const std::vector<std::string>& hosts, std::string_view host) {
    return std::ranges::any_of(hosts, [&](std::string_view one) { return one == "*" || host == one || (one.starts_with("*.") && host.ends_with(one.substr(1))); });
}

std::string answer_to(int status, std::string_view why) {
    const std::string_view name = status == 400 ? "Bad Request" : status == 403 ? "Forbidden" : status == 431 ? "Request Header Fields Too Large" : "Bad Gateway";
    return std::format("HTTP/1.1 {} {}\r\nContent-Type: text/plain; charset=utf-8\r\nContent-Length: {}\r\nConnection: close\r\n\r\nluban: {}\n",
                       status, name, why.size() + 8, why);
}

namespace {

// Both ways these are written.
constexpr std::string_view kHttps[] = {"https_proxy", "HTTPS_PROXY"}, kHttp[] = {"http_proxy", "HTTP_PROXY"},
                           kAll[] = {"all_proxy", "ALL_PROXY"}, kNone[] = {"no_proxy", "NO_PROXY"};

std::string value_of(const std::vector<std::string>& variables, std::span<const std::string_view> names) {
    for (const auto name : names)
        for (const auto& v : variables)
            if (v.size() > name.size() + 1 && v.starts_with(name) && v[name.size()] == '=') return v.substr(name.size() + 1);
    return {};
}

}  // namespace

Proxies proxies_of(const std::vector<std::string>& variables) {
    return {value_of(variables, kHttps), value_of(variables, kHttp), value_of(variables, kAll), value_of(variables, kNone)};
}

std::string proxy_for(const Proxies& proxies, std::string_view host, bool tunnel) {
    for (const auto part : proxies.none | std::views::split(',')) {
        auto one = small(std::string_view{part});
        std::erase(one, ' ');
        while (one.starts_with('*') || one.starts_with('.')) {
            if (one == "*") return {};
            one.erase(0, 1);
        }
        if (!one.empty() && (host == one || (host.size() > one.size() && host.ends_with(one) && host[host.size() - one.size() - 1] == '.'))) return {};
    }
    const auto& own = tunnel ? proxies.https : proxies.http;
    return own.empty() ? proxies.all : own;
}

std::vector<std::string> without_proxies(std::vector<std::string> variables) {
    const auto is = [](const std::string& v, std::span<const std::string_view> names) {
        return std::ranges::any_of(names, [&](std::string_view name) { return v.size() > name.size() && v.starts_with(name) && v[name.size()] == '='; });
    };
    std::erase_if(variables, [&](const std::string& v) { return is(v, kHttps) || is(v, kHttp) || is(v, kAll) || is(v, kNone); });
    return variables;
}

std::vector<std::string> with_proxies(std::vector<std::string> variables, const Proxies& proxies) {
    variables = without_proxies(std::move(variables));
    const std::pair<std::string_view, const std::string&> all[] = {{kHttps[0], proxies.https}, {kHttp[0], proxies.http}, {kAll[0], proxies.all}, {kNone[0], proxies.none}};
    for (const auto& [name, value] : all)
        if (!value.empty()) variables.push_back(std::format("{}={}", name, value));
    return variables;
}

std::vector<std::string> led_to(std::vector<std::string> variables, std::uint16_t port) {
    variables = without_proxies(std::move(variables));
    const auto at = std::format("http://127.0.0.1:{}", port);
    for (const auto names : {std::span{kHttps}, std::span{kHttp}, std::span{kAll}})
        for (const auto name : names) variables.push_back(std::format("{}={}", name, at));
    for (const auto name : kNone) variables.push_back(std::format("{}=localhost,127.0.0.1,::1", name));
    variables.push_back("NODE_USE_ENV_PROXY=1");    // node asks for no proxy unless it is told to
    return variables;
}

}  // namespace luban

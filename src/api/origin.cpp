#include "api/origin.hpp"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <system_error>

namespace webv::api {
namespace {

std::string toLower(std::string_view text) {
    std::string lower(text);
    std::ranges::transform(lower, lower.begin(), [](char c) {
        return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    });
    return lower;
}

std::uint16_t defaultPort(std::string_view scheme) {
    return scheme == "https" ? 443 : 80;
}

bool consists(std::string_view text, std::string_view allowed) {
    return !text.empty() && text.find_first_not_of(allowed) == std::string_view::npos;
}

// Takes a lower-case host.
bool isHost(std::string_view host) {
    if (host.size() > 2 && host.front() == '[' && host.back() == ']') {
        return consists(host.substr(1, host.size() - 2), "0123456789abcdef:.");
    }
    return consists(host, "0123456789abcdefghijklmnopqrstuvwxyz-.");
}

std::optional<std::uint16_t> parsePort(std::string_view text) {
    std::uint16_t port = 0;
    const char *end = text.data() + text.size();
    const auto [last, error] = std::from_chars(text.data(), end, port);
    if (error != std::errc{} || last != end || port == 0) {
        return std::nullopt;
    }
    return port;
}

// Where ":port" starts, or npos. The colons of an IPv6 address are in brackets.
std::size_t findPortSeparator(std::string_view authority) {
    const auto bracket = authority.rfind(']');
    return authority.find(':', bracket == std::string_view::npos ? 0 : bracket);
}

}  // namespace

std::optional<Origin> parseOrigin(std::string_view url) {
    const auto separator = url.find("://");
    if (separator == std::string_view::npos) {
        return std::nullopt;
    }
    Origin origin{.scheme = toLower(url.substr(0, separator))};
    if (origin.scheme != "http" && origin.scheme != "https") {
        return std::nullopt;
    }
    auto authority = url.substr(separator + 3);
    if (authority.ends_with('/')) {
        authority.remove_suffix(1);
    }
    const auto colon = findPortSeparator(authority);
    const auto port = colon == std::string_view::npos ? defaultPort(origin.scheme)
                                                      : parsePort(authority.substr(colon + 1));
    origin.host = toLower(authority.substr(0, colon));
    if (!port || !isHost(origin.host)) {
        return std::nullopt;
    }
    origin.port = *port;
    return origin;
}

Origin makeBoundOrigin(std::string_view bindAddress, std::uint16_t port) {
    std::string host = toLower(bindAddress);
    if (host == "0.0.0.0") {
        host = "127.0.0.1";
    } else if (host == "::") {
        host = "[::1]";
    } else if (host.find(':') != std::string::npos) {
        host.insert(0, "[").append("]");
    }
    return {.scheme = "http", .host = host, .port = port};
}

std::string toUrl(const Origin &origin) {
    return origin.scheme + "://" + origin.host + ":" + std::to_string(origin.port);
}

bool matchesHost(const Origin &origin, std::string_view hostHeader) {
    const auto host = toLower(hostHeader);
    return host == origin.host + ":" + std::to_string(origin.port)
        || (origin.port == defaultPort(origin.scheme) && host == origin.host);
}

}  // namespace webv::api

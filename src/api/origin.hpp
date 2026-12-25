#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace webv::api {

// Scheme, host, and port of a URL. The host is in lower case, and an IPv6
// address keeps its brackets.
struct Origin {
    std::string scheme = "";
    std::string host = "";
    std::uint16_t port = 0;
};

// Accepts http and https URLs without a path, for example http://127.0.0.1:7080.
std::optional<Origin> parseOrigin(std::string_view url);

// Where a browser on this machine reaches a server bound to the address.
Origin makeBoundOrigin(std::string_view bindAddress, std::uint16_t port);

std::string toUrl(const Origin &origin);

// Whether a Host header names this origin. The default port may be left out.
bool matchesHost(const Origin &origin, std::string_view hostHeader);

}  // namespace webv::api

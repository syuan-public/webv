#include "api/auth_middleware.hpp"

#include <nlohmann/json.hpp>

#include <string_view>

namespace webv::api {
namespace {

void answerError(httplib::Response &response, int status, const std::string &code,
                 const std::string &message) {
    const nlohmann::json body{
        {"error", {{"code", code}, {"message", message}, {"details", nlohmann::json::object()}}}};
    response.status = status;
    response.set_content(body.dump(), "application/json");
}

// Everything under /api needs a session, so a new route is protected by default.
bool needsSession(std::string_view path) {
    return path.starts_with("/api/") && path != "/api/health" && path != "/api/session/launch";
}

// The value of a cookie in "first=1; second=2", or empty.
std::string_view findCookie(std::string_view header, std::string_view name) {
    while (!header.empty()) {
        const auto end = header.find(';');
        auto cookie = header.substr(0, end);
        header = end == std::string_view::npos ? std::string_view{} : header.substr(end + 1);
        while (cookie.starts_with(' ')) {
            cookie.remove_prefix(1);
        }
        if (cookie.starts_with(name) && cookie.substr(name.size()).starts_with('=')) {
            return cookie.substr(name.size() + 1);
        }
    }
    return {};
}

}  // namespace

std::string sessionCookieName(const Origin &publicOrigin) {
    return "webv_session_" + std::to_string(publicOrigin.port);
}

httplib::Server::HandlerResponse checkAccess(const AllowedOrigins &origins,
                                             const SessionStore &sessions,
                                             const httplib::Request &request,
                                             httplib::Response &response) {
    const auto host = request.get_header_value("Host");
    if (!matchesHost(origins.publicOrigin, host) && !matchesHost(origins.boundOrigin, host)) {
        answerError(response, 403, "forbidden", "The Host header is not allowed.");
        return httplib::Server::HandlerResponse::Handled;
    }
    const auto cookies = request.get_header_value("Cookie");
    const auto name = sessionCookieName(origins.publicOrigin);
    if (needsSession(request.path) && !sessions.isAuthenticated(findCookie(cookies, name))) {
        answerUnauthorized(response, "A session is required.");
        return httplib::Server::HandlerResponse::Handled;
    }
    return httplib::Server::HandlerResponse::Unhandled;
}

void answerUnauthorized(httplib::Response &response, const std::string &message) {
    answerError(response, 401, "unauthorized", message);
}

}  // namespace webv::api

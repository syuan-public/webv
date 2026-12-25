#pragma once

#include "api/origin.hpp"
#include "api/session_store.hpp"

#include <httplib.h>

#include <string>

namespace webv::api {

// The origins under which a browser may address the service (ADR 0008).
struct AllowedOrigins {
    Origin publicOrigin{};
    Origin boundOrigin{};
};

// Browsers do not separate cookies by port, so the name does.
std::string sessionCookieName(const Origin &publicOrigin);

// Runs before routing. Answers 403 for a foreign Host header, and 401 for an API
// request without a session, unless the route needs none.
httplib::Server::HandlerResponse checkAccess(const AllowedOrigins &origins,
                                             const SessionStore &sessions,
                                             const httplib::Request &request,
                                             httplib::Response &response);

void answerUnauthorized(httplib::Response &response, const std::string &message);

}  // namespace webv::api

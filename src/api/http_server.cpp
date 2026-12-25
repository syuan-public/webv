#include "api/http_server.hpp"

#include "api/auth_middleware.hpp"
#include "api/health.hpp"
#include "api/origin.hpp"
#include "api/session_store.hpp"
#include "infrastructure/secure_random.hpp"
#include "infrastructure/static_resources.hpp"

#include <httplib.h>

#include <chrono>
#include <exception>
#include <iostream>
#include <optional>
#include <thread>
#include <utility>

namespace webv::api {
namespace {

// The library default lets a second process share the port instead of failing to
// bind: SO_REUSEPORT on Linux, and SO_REUSEADDR on Windows, where it means more
// than on Linux.
void setSocketOptions(socket_t socket) {
#ifdef _WIN32
    const int option = SO_EXCLUSIVEADDRUSE;
#else
    const int option = SO_REUSEADDR;
#endif
    const int yes = 1;
    setsockopt(socket, SOL_SOCKET, option, reinterpret_cast<const char *>(&yes), sizeof(yes));
}

void handleHealth(const httplib::Request &, httplib::Response &response) {
    response.set_content(makeHealthPayload().dump(), "application/json");
}

void handleIndex(const infrastructure::StaticResources &resources, const httplib::Request &,
                 httplib::Response &response) {
    const auto page = resources.read("index.html");
    if (!page) {
        response.status = 404;
        return;
    }
    response.set_content(*page, "text/html; charset=utf-8");
}

void setSessionCookie(httplib::Response &response, const AllowedOrigins &origins,
                      const std::string &valueAndLifetime) {
    response.set_header("Set-Cookie",
                        sessionCookieName(origins.publicOrigin) + "=" + valueAndLifetime
                            + "; HttpOnly; SameSite=Strict; Path=/");
}

// Redirects, so that the secret leaves the address bar and the history.
void handleLaunch(const AllowedOrigins &origins, SessionStore &sessions,
                  const httplib::Request &request, httplib::Response &response) {
    response.set_header("Cache-Control", "no-store");
    if (!sessions.redeem(request.get_param_value("secret"), std::chrono::steady_clock::now())) {
        answerUnauthorized(response, "The launch link is invalid, used, or expired.");
        return;
    }
    setSessionCookie(response, origins, sessions.sessionId());
    response.set_redirect("/", 303);
}

void handleLogout(const AllowedOrigins &origins, SessionStore &sessions,
                  httplib::Response &response) {
    sessions.revoke();
    setSessionCookie(response, origins, "; Max-Age=0");
    response.status = 204;
}

std::optional<SessionTokens> makeSessionTokens() {
    auto startupSecret = infrastructure::makeRandomToken();
    auto sessionId = infrastructure::makeRandomToken();
    if (!startupSecret || !sessionId) {
        return std::nullopt;
    }
    return SessionTokens{std::move(*startupSecret), std::move(*sessionId)};
}

// The catch-all of the request threads (ADR 0012).
void handleEscapedException(const httplib::Request &, httplib::Response &response,
                            const std::exception_ptr &) {
    std::cerr << "webv: internal_error while handling a request\n";
    response.status = 500;
    response.set_content(
        R"({"error":{"code":"internal_error","message":"Unexpected failure.","details":{}}})",
        "application/json");
}

std::optional<std::uint16_t> bindServer(httplib::Server &server, const CliOptions &options) {
    if (options.port == 0) {
        const int port = server.bind_to_any_port(options.bindAddress);
        if (port < 0) {
            return std::nullopt;
        }
        return static_cast<std::uint16_t>(port);
    }
    if (!server.bind_to_port(options.bindAddress, options.port)) {
        return std::nullopt;
    }
    return options.port;
}

}  // namespace

struct HttpServer::Impl {
    explicit Impl(CliOptions given) : options(std::move(given)), resources(options.resourceRoot) {}

    void registerRoutes();
    void listen();

    CliOptions options;
    infrastructure::StaticResources resources;
    // Both are set before the server listens; only the store changes afterwards.
    AllowedOrigins origins;
    std::optional<SessionStore> sessions;
    httplib::Server server;
    std::thread listener;
    bool started = false;
};

void HttpServer::Impl::registerRoutes() {
    using httplib::Request;
    using httplib::Response;
    server.set_pre_routing_handler([this](const Request &request, Response &response) {
        return checkAccess(origins, *sessions, request, response);
    });
    server.Get("/api/health", handleHealth);
    server.Get("/api/session/launch", [this](const Request &request, Response &response) {
        handleLaunch(origins, *sessions, request, response);
    });
    server.Post("/api/session/logout", [this](const Request &, Response &response) {
        handleLogout(origins, *sessions, response);
    });
    server.Get("/", [this](const Request &request, Response &response) {
        handleIndex(resources, request, response);
    });
}

void HttpServer::Impl::listen() {
    listener = std::thread([this] {
        try {
            server.listen_after_bind();
        } catch (const std::exception &error) {
            std::cerr << "webv: internal_error in the listener: " << error.what() << '\n';
        }
    });
    // stop() has no effect on a server that is not running yet.
    server.wait_until_ready();
}

HttpServer::HttpServer(CliOptions options) : impl_(std::make_unique<Impl>(std::move(options))) {
    impl_->server.set_socket_options(setSocketOptions);
    impl_->server.set_exception_handler(handleEscapedException);
    impl_->registerRoutes();
}

HttpServer::~HttpServer() {
    stop();
}

std::variant<ServerBinding, StartError> HttpServer::start() {
    if (impl_->started) {
        return StartError{"the server was already started"};
    }
    const auto &publicBaseUrl = impl_->options.publicBaseUrl;
    const auto publicOrigin = parseOrigin(publicBaseUrl);
    if (!publicOrigin && !publicBaseUrl.empty()) {
        return StartError{"--public-base-url must look like http://127.0.0.1:7080"};
    }
    const auto tokens = makeSessionTokens();
    if (!tokens) {
        return StartError{"the system has no secure random numbers"};
    }
    const auto port = bindServer(impl_->server, impl_->options);
    if (!port) {
        return StartError{"cannot listen on " + impl_->options.bindAddress + " port "
                          + std::to_string(impl_->options.port)};
    }
    impl_->started = true;
    impl_->origins.boundOrigin = makeBoundOrigin(impl_->options.bindAddress, *port);
    impl_->origins.publicOrigin = publicOrigin.value_or(impl_->origins.boundOrigin);
    impl_->sessions.emplace(*tokens, std::chrono::steady_clock::now());
    impl_->listen();
    return ServerBinding{
        impl_->options.bindAddress, *port,
        toUrl(impl_->origins.publicOrigin) + "/api/session/launch?secret=" + tokens->startupSecret};
}

void HttpServer::wait() {
    if (impl_->listener.joinable()) {
        impl_->listener.join();
    }
}

void HttpServer::stop() {
    impl_->server.stop();
    wait();
}

}  // namespace webv::api

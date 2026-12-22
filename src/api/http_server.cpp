#include "api/http_server.hpp"

#include "api/health.hpp"
#include "infrastructure/static_resources.hpp"

#include <httplib.h>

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

    CliOptions options;
    infrastructure::StaticResources resources;
    httplib::Server server;
    std::thread listener;
    bool started = false;
};

HttpServer::HttpServer(CliOptions options) : impl_(std::make_unique<Impl>(std::move(options))) {
    impl_->server.set_socket_options(setSocketOptions);
    impl_->server.set_exception_handler(handleEscapedException);
    impl_->server.Get("/api/health", handleHealth);
    impl_->server.Get("/", [this](const httplib::Request &request, httplib::Response &response) {
        handleIndex(impl_->resources, request, response);
    });
}

HttpServer::~HttpServer() {
    stop();
}

std::variant<ServerBinding, StartError> HttpServer::start() {
    if (impl_->started) {
        return StartError{"the server was already started"};
    }
    const auto port = bindServer(impl_->server, impl_->options);
    if (!port) {
        return StartError{"cannot listen on " + impl_->options.bindAddress + " port "
                          + std::to_string(impl_->options.port)};
    }
    impl_->started = true;
    impl_->listener = std::thread([this] {
        try {
            impl_->server.listen_after_bind();
        } catch (const std::exception &error) {
            std::cerr << "webv: internal_error in the listener: " << error.what() << '\n';
        }
    });
    // stop() has no effect on a server that is not running yet.
    impl_->server.wait_until_ready();
    return ServerBinding{impl_->options.bindAddress, *port};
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

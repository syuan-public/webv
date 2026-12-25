#pragma once

#include "api/cli_options.hpp"
#include "webv/core/export.h"

#include <cstdint>
#include <memory>
#include <string>
#include <variant>

namespace webv::api {

struct ServerBinding {
    std::string host = "";
    std::uint16_t port = 0;
    std::string launchUrl = "";  // holds the startup secret: never log it
};

struct StartError {
    std::string message = "";
};

// Not thread-safe: call every member from the thread that owns the server.
class HttpServer {
  public:
    WEBV_CORE_EXPORT explicit HttpServer(CliOptions options);
    WEBV_CORE_EXPORT ~HttpServer();

    HttpServer(const HttpServer &) = delete;
    HttpServer &operator=(const HttpServer &) = delete;

    // Binds, then listens on a background thread. A server starts only once.
    WEBV_CORE_EXPORT std::variant<ServerBinding, StartError> start();
    // Blocks until the listener ends.
    WEBV_CORE_EXPORT void wait();
    WEBV_CORE_EXPORT void stop();

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace webv::api

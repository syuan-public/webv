#pragma once

#include "webv/core/export.h"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <variant>

namespace webv::api {

struct CliOptions {
    std::string bindAddress = "127.0.0.1";
    std::uint16_t port = 0;  // 0 = any free port
    bool openBrowser = true;
    bool printVersion = false;
    bool printHelp = false;
    std::string publicBaseUrl;  // empty = bound origin
};

struct CliError {
    std::string message;
};

// Takes the arguments after the program name.
WEBV_CORE_EXPORT std::variant<CliOptions, CliError>
parseCliOptions(std::span<const std::string_view> arguments);

}  // namespace webv::api

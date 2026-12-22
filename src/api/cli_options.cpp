#include "api/cli_options.hpp"

#include <charconv>
#include <cstddef>
#include <optional>

namespace webv::api {
namespace {

bool takesValue(std::string_view option) {
    return option == "--bind" || option == "--port" || option == "--public-base-url"
        || option == "--resource-root";
}

// Another option is not a value. "-1" is, so that it is reported as a bad port.
bool isValue(std::string_view text) {
    if (text.empty()) {
        return false;
    }
    return text.front() != '-' || (text.size() > 1 && text[1] >= '0' && text[1] <= '9');
}

std::optional<std::uint16_t> parsePort(std::string_view text) {
    std::uint16_t port = 0;
    const char *end = text.data() + text.size();
    const auto [last, error] = std::from_chars(text.data(), end, port);
    if (error != std::errc{} || last != end) {
        return std::nullopt;
    }
    return port;
}

std::optional<CliError> applyValue(CliOptions &options, std::string_view option,
                                   std::string_view value) {
    if (option == "--bind") {
        options.bindAddress = value;
    } else if (option == "--public-base-url") {
        options.publicBaseUrl = value;
    } else if (option == "--resource-root") {
        options.resourceRoot = value;
    } else if (const auto port = parsePort(value)) {
        options.port = *port;
    } else {
        return CliError{"--port must be a number from 0 to 65535"};
    }
    return std::nullopt;
}

bool applyFlag(CliOptions &options, std::string_view option) {
    if (option == "--no-browser") {
        options.openBrowser = false;
    } else if (option == "--version" || option == "-v") {
        options.printVersion = true;
    } else if (option == "--help" || option == "-h") {
        options.printHelp = true;
    } else {
        return false;
    }
    return true;
}

}  // namespace

std::variant<CliOptions, CliError> parseCliOptions(std::span<const std::string_view> arguments) {
    CliOptions options;
    for (std::size_t i = 0; i < arguments.size(); ++i) {
        const std::string_view option = arguments[i];
        if (takesValue(option)) {
            if (i + 1 >= arguments.size() || !isValue(arguments[i + 1])) {
                return CliError{std::string(option) + " requires a value"};
            }
            if (auto error = applyValue(options, option, arguments[++i])) {
                return *error;
            }
        } else if (!applyFlag(options, option)) {
            return CliError{"unknown option: " + std::string(option)};
        }
    }
    return options;
}

}  // namespace webv::api

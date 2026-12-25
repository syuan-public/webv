#include "api/cli_options.hpp"
#include "api/http_server.hpp"
#include "core/version.hpp"
#include "infrastructure/browser.hpp"

#include <cstdio>
#include <iostream>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace {

void printUsage(std::string_view program) {
    std::cout << "Usage: " << program << " [options]\n"
              << " --bind <address>: Address to listen on (default 127.0.0.1)\n"
              << " --port <number>: Port to listen on (default 0, any free port)\n"
              << " --no-browser: Print the sign-in link instead of opening a browser\n"
              << " --public-base-url <url>: Origin the browser uses to reach webv\n"
              << " --resource-root <dir>: Directory of the static files to serve\n"
              << " --version, -v: Show version information\n"
              << " --help, -h: Show this help message\n";
}

// The only place that may show the startup secret, and only once (ADR 0008).
void offerSession(const std::string &launchUrl, bool openBrowser) {
    if (openBrowser && webv::infrastructure::openBrowser(launchUrl)) {
        return;
    }
    std::cout << "Open this link within 5 minutes to sign in; it works once: " << launchUrl
              << std::endl;
}

int serve(const webv::api::CliOptions &options) {
    webv::api::HttpServer server(options);
    const auto started = server.start();
    if (const auto *error = std::get_if<webv::api::StartError>(&started)) {
        std::cerr << "webv: " << error->message << '\n';
        return 1;
    }
    const auto &binding = std::get<webv::api::ServerBinding>(started);
    std::cout << "webv " << webv::core::version() << " listening on http://" << binding.host << ':'
              << binding.port << std::endl;
    offerSession(binding.launchUrl, options.openBrowser);
    server.wait();
    return 0;
}

int run(int argc, char *argv[]) {
    std::vector<std::string_view> arguments;
    for (int i = 1; i < argc; ++i) {
        arguments.emplace_back(argv[i]);
    }

    const auto parsed = webv::api::parseCliOptions(arguments);
    if (const auto *error = std::get_if<webv::api::CliError>(&parsed)) {
        std::cerr << "webv: " << error->message << " (see --help)\n";
        return 1;
    }

    const auto &options = std::get<webv::api::CliOptions>(parsed);
    if (options.printHelp) {
        printUsage(argv[0]);
        return 0;
    }
    if (options.printVersion) {
        std::cout << "webv " << webv::core::version() << '\n';
        return 0;
    }
    return serve(options);
}

}  // namespace

// The catch-all of the main thread (ADR 0012).
int main(int argc, char *argv[]) {
    try {
        return run(argc, argv);
    } catch (...) {
        std::fputs("webv: internal_error\n", stderr);
        return 1;
    }
}

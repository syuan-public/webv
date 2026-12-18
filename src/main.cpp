#include "core/version.hpp"

#include <iostream>
#include <string>

int main(int argc, char *argv[])
{
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--version" || arg == "-v") {
            std::cout << "webv " << webv::core::version() << '\n';
            return 0;
        }
        if (arg == "--help" || arg == "-h") {
            std::cout << "Usage: " << argv[0] << " [options]\n"
                << " --version, -v: Show version information\n"
                << " --help, -h: Show this help message\n"
                << "\n"
                << " --public-base-url <url>: Origin the browser uses to reach webv\n";
            return 0;
        }
        if (arg == "--public-base-url") {
            const std::string value = i + 1 < argc ? argv[i + 1] : "";
            if (value.empty() || value.front() == '-') {
                std::cerr << "webv: --public-base-url requires a value\n";
                return 1;
            }
            // the value is unused until there is a server to apply it to
            ++i;
        }
    }

    // this stays for now as webv has no features implemented yet
    std::cout << "webv " << webv::core::version() << '\n';
    return 0;
}

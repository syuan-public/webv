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
                << " --help, -h: Show this help message\n";
            return 0;
        }
    }

    // this stays for now as webv has no features implemented yet
    std::cout << "webv " << webv::core::version() << '\n';
    return 0;
}

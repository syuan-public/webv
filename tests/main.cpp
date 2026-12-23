#include <gtest/gtest.h>

#ifdef _WIN32
#include <filesystem>
#include <random>
#include <string>
#include <system_error>
#endif

#ifdef _WIN32
namespace {

// Windows creates symbolic links only in Developer Mode or as administrator.
bool canCreateSymbolicLinks() {
    std::error_code error;
    const auto directory = std::filesystem::temp_directory_path(error);
    if (error) {
        return false;
    }
    const auto link = directory / ("webv-link-" + std::to_string(std::random_device{}()));
    std::filesystem::create_symlink("webv-link-target", link, error);
    if (error) {
        return false;
    }
    std::filesystem::remove(link, error);
    return true;
}

// Adds to the exclusions, which follow the first '-' of a filter.
void excludeTests(const std::string &pattern) {
    const std::string filter = GTEST_FLAG_GET(filter);
    const auto *separator = filter.find('-') == std::string::npos ? "-" : ":";
    GTEST_FLAG_SET(filter, filter + separator + pattern);
}

}  // namespace
#endif

int main(int argc, char **argv) {
    ::testing::InitGoogleTest(&argc, argv);
#ifdef _WIN32
    // Filtered here, not in CMake: Visual Studio's Google Test adapter lists and
    // runs this program without CTest, and reports a skipped test as a crash.
    if (!canCreateSymbolicLinks()) {
        excludeTests("StaticResourcesOnDisk.*Link*");
    }
#endif
    return RUN_ALL_TESTS();
}

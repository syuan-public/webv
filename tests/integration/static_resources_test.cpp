#include "infrastructure/static_resources.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <system_error>

namespace {

// A disposable tree: <base>/root is the resource root, and <base>/outside holds
// a file that must never be served.
class StaticResourcesOnDisk : public ::testing::Test {
  protected:
    void SetUp() override {
        base = std::filesystem::temp_directory_path()
            / ("webv-static-" + std::to_string(std::random_device{}()));
        root = base / "root";
        ASSERT_TRUE(std::filesystem::create_directories(root / "nested"));
        ASSERT_TRUE(std::filesystem::create_directories(base / "outside"));
        std::ofstream(root / "inside.txt") << "inside";
        std::ofstream(base / "outside" / "secret.txt") << "secret";
    }

    void TearDown() override {
        std::error_code ignored;
        std::filesystem::remove_all(base, ignored);
    }

    std::filesystem::path base;
    std::filesystem::path root;
};

TEST_F(StaticResourcesOnDisk, ReturnsNothingThroughFileLinkLeavingRoot) {
    std::error_code error;
    std::filesystem::create_symlink(base / "outside" / "secret.txt", root / "link.txt", error);
    if (error) {
        GTEST_SKIP() << "cannot create symbolic links: " << error.message();
    }
    const webv::infrastructure::StaticResources resources{root};

    EXPECT_FALSE(resources.read("link.txt").has_value());
}

TEST_F(StaticResourcesOnDisk, ReturnsNothingThroughDirectoryLinkLeavingRoot) {
    std::error_code error;
    std::filesystem::create_directory_symlink(base / "outside", root / "linked", error);
    if (error) {
        GTEST_SKIP() << "cannot create symbolic links: " << error.message();
    }
    const webv::infrastructure::StaticResources resources{root};

    EXPECT_FALSE(resources.read("linked/secret.txt").has_value());
}

// The guard judges where a link leads, so it does not reject every link.
TEST_F(StaticResourcesOnDisk, ReadsThroughLinkStayingInsideRoot) {
    std::error_code error;
    std::filesystem::create_symlink(root / "inside.txt", root / "alias.txt", error);
    if (error) {
        GTEST_SKIP() << "cannot create symbolic links: " << error.message();
    }
    const webv::infrastructure::StaticResources resources{root};

    EXPECT_EQ(resources.read("alias.txt"), "inside");
}

TEST_F(StaticResourcesOnDisk, ReturnsNothingForDirectory) {
    const webv::infrastructure::StaticResources resources{root};

    EXPECT_FALSE(resources.read("nested").has_value());
    EXPECT_FALSE(resources.read(".").has_value());
    EXPECT_FALSE(resources.read("").has_value());
}

#ifndef _WIN32
// Not on Windows: std::filesystem::permissions can only make a file read-only there.
TEST_F(StaticResourcesOnDisk, ReturnsNothingForUnreadableFile) {
    std::filesystem::permissions(root / "inside.txt", std::filesystem::perms::none);
    if (std::ifstream(root / "inside.txt")) {
        GTEST_SKIP() << "file permissions do not prevent reading here";
    }
    const webv::infrastructure::StaticResources resources{root};

    EXPECT_FALSE(resources.read("inside.txt").has_value());
}
#endif

}  // namespace

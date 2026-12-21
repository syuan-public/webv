#include "core/version.hpp"

#include <gtest/gtest.h>

TEST(SharedLibraryBuild, ExportedVersionIsLinkedFromWebvCore) {
#ifdef NDEBUG
    EXPECT_EQ(webv::core::version(), "0.1.0");
#else
    EXPECT_EQ(webv::core::version(), "0.1.0-dev");
#endif
}

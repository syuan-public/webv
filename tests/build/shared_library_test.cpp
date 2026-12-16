#include "core/version.h"

#include <gtest/gtest.h>

TEST(SharedLibraryBuild, ExportedVersionIsLinkedFromWebvCore)
{
    EXPECT_EQ(webv::core::version(), "0.1.0-dev");
}

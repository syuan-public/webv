#include "api/cli_options.hpp"

#include <gtest/gtest.h>

#include <array>
#include <string_view>
#include <variant>

namespace {

TEST(CliOptionsParsing, StoresResourceRoot)
{
    const std::array<std::string_view, 2> arguments{"--resource-root", "resources/dev"};

    const auto parsed = webv::api::parseCliOptions(arguments);

    ASSERT_TRUE(std::holds_alternative<webv::api::CliOptions>(parsed));
    EXPECT_EQ(std::get<webv::api::CliOptions>(parsed).resourceRoot, "resources/dev");
}

}  // namespace

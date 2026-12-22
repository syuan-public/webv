#include "api/cli_options.hpp"

#include <gtest/gtest.h>

#include <array>
#include <string_view>
#include <variant>

namespace {

TEST(CliOptionsParsing, StoresResourceRoot) {
    const std::array<std::string_view, 2> arguments{"--resource-root", "resources/dev"};

    const auto parsed = webv::api::parseCliOptions(arguments);

    ASSERT_TRUE(std::holds_alternative<webv::api::CliOptions>(parsed));
    EXPECT_EQ(std::get<webv::api::CliOptions>(parsed).resourceRoot, "resources/dev");
}

TEST(CliOptionsParsing, AcceptsShortVersionFlag) {
    const std::array<std::string_view, 1> arguments{"-v"};

    const auto parsed = webv::api::parseCliOptions(arguments);

    ASSERT_TRUE(std::holds_alternative<webv::api::CliOptions>(parsed));
    EXPECT_TRUE(std::get<webv::api::CliOptions>(parsed).printVersion);
}

TEST(CliOptionsParsing, AcceptsShortHelpFlag) {
    const std::array<std::string_view, 1> arguments{"-h"};

    const auto parsed = webv::api::parseCliOptions(arguments);

    ASSERT_TRUE(std::holds_alternative<webv::api::CliOptions>(parsed));
    EXPECT_TRUE(std::get<webv::api::CliOptions>(parsed).printHelp);
}

TEST(CliOptionsParsing, RejectsAnEmptyValue) {
    const std::array<std::string_view, 2> arguments{"--public-base-url", ""};

    const auto parsed = webv::api::parseCliOptions(arguments);

    ASSERT_TRUE(std::holds_alternative<webv::api::CliError>(parsed));
    EXPECT_EQ(std::get<webv::api::CliError>(parsed).message,
              "--public-base-url requires a value");
}

}  // namespace

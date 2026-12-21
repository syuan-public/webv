#include "api/http_server.hpp"
#include "infrastructure/static_resources.hpp"

#include <gtest/gtest.h>
#include <httplib.h>

#include <filesystem>
#include <string>
#include <variant>

namespace {

class StaticPage : public ::testing::Test {
  protected:
    void SetUp() override
    {
        const auto started = server.start();
        ASSERT_TRUE(std::holds_alternative<webv::api::ServerBinding>(started));
        binding = std::get<webv::api::ServerBinding>(started);
    }

    void TearDown() override { server.stop(); }

    webv::api::HttpServer server{webv::api::CliOptions{
        .resourceRoot = WEBV_DEV_RESOURCE_ROOT
    }};
    webv::api::ServerBinding binding{};
};

TEST_F(StaticPage, ServesDevelopmentPage)
{
    httplib::Client client(binding.host, binding.port);
    const auto response = client.Get("/");

    ASSERT_TRUE(response);
    EXPECT_EQ(response->status, 200);
    EXPECT_NE(response->get_header_value("Content-Type").find("text/html"),
              std::string::npos);
}

TEST_F(StaticPage, ContainsDevelopmentShellText)
{
    httplib::Client client(binding.host, binding.port);
    const auto response = client.Get("/");

    ASSERT_TRUE(response);
    EXPECT_NE(response->body.find("webv development shell"), std::string::npos);
}

TEST_F(StaticPage, ReturnsNotFoundWhenThePageIsMissing)
{
    webv::api::HttpServer serverWithoutPage{webv::api::CliOptions{
        .resourceRoot = std::filesystem::path(WEBV_DEV_RESOURCE_ROOT) / "does-not-exist"
    }};
    const auto started = serverWithoutPage.start();
    ASSERT_TRUE(std::holds_alternative<webv::api::ServerBinding>(started));
    const auto serverWithoutPageBinding = std::get<webv::api::ServerBinding>(started);

    httplib::Client client(serverWithoutPageBinding.host, serverWithoutPageBinding.port);
    const auto response = client.Get("/");

    ASSERT_TRUE(response);
    EXPECT_EQ(response->status, 404);
}

TEST(StaticResources, ReturnsNothingOutsideRoot)
{
    const webv::infrastructure::StaticResources resources{WEBV_DEV_RESOURCE_ROOT};

    const auto cmakeRelativePath = "../../CMakeLists.txt";
    const auto cmakePath = std::filesystem::path(WEBV_DEV_RESOURCE_ROOT) / cmakeRelativePath;
    ASSERT_TRUE(std::filesystem::exists(cmakePath.lexically_normal()));

    EXPECT_FALSE(resources.read(cmakeRelativePath).has_value());
    EXPECT_FALSE(resources.read(cmakePath.lexically_normal().string()).has_value());
}

}  // namespace

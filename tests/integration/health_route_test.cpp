#include "api/http_server.hpp"
#include "core/version.hpp"

#include <gtest/gtest.h>
#include <httplib.h>
#include <nlohmann/json.hpp>

#include <string>
#include <variant>

namespace {

using webv::api::CliOptions;
using webv::api::HttpServer;
using webv::api::ServerBinding;
using webv::api::StartError;

class HealthRoute : public ::testing::Test {
  protected:
    void SetUp() override
    {
        const auto started = server.start();
        ASSERT_TRUE(std::holds_alternative<ServerBinding>(started));
        binding = std::get<ServerBinding>(started);
    }

    void TearDown() override { server.stop(); }

    HttpServer server{CliOptions{}};
    ServerBinding binding{};
};

TEST_F(HealthRoute, ReportsTheSelectedLoopbackPort)
{
    EXPECT_EQ(binding.host, "127.0.0.1");
    EXPECT_NE(binding.port, 0);
}

TEST_F(HealthRoute, ReturnsTheDocumentedPayload)
{
    httplib::Client client(binding.host, binding.port);
    const auto response = client.Get("/api/health");

    ASSERT_TRUE(response);
    EXPECT_EQ(response->status, 200);
    EXPECT_NE(response->get_header_value("Content-Type").find("application/json"),
              std::string::npos);
    const auto body = nlohmann::json::parse(response->body, nullptr, false);
    const nlohmann::json expected{
        {"status", "ok"}, {"service", "webv"}, {"version", webv::core::version()}};
    EXPECT_EQ(body, expected);
}

TEST_F(HealthRoute, SecondServerCannotShareThePort)
{
    CliOptions options;
    options.port = binding.port;
    HttpServer second(options);

    EXPECT_TRUE(std::holds_alternative<StartError>(second.start()));
}

TEST_F(HealthRoute, ServerStartsOnlyOnce)
{
    EXPECT_TRUE(std::holds_alternative<StartError>(server.start()));
}

}  // namespace

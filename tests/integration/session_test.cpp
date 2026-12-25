#include "api/http_server.hpp"

#include <gtest/gtest.h>
#include <httplib.h>
#include <nlohmann/json.hpp>

#include <memory>
#include <string>
#include <utility>
#include <variant>

namespace {

// Any route except health and launch needs a session, even one that does not exist.
constexpr auto protectedRoute = "/api/does-not-exist";

std::string errorCode(const std::string &body) {
    const auto json = nlohmann::json::parse(body, nullptr, false);
    const auto code = nlohmann::json::json_pointer("/error/code");
    return json.contains(code) ? json.at(code).get<std::string>() : "";
}

class SessionBoundary : public ::testing::Test {
  protected:
    void SetUp() override { start({.resourceRoot = WEBV_DEV_RESOURCE_ROOT}); }

    void start(webv::api::CliOptions options) {
        server = std::make_unique<webv::api::HttpServer>(std::move(options));
        const auto started = server->start();
        ASSERT_TRUE(std::holds_alternative<webv::api::ServerBinding>(started));
        binding = std::get<webv::api::ServerBinding>(started);
    }

    // The path and query of the launch URL.
    std::string launchTarget() const {
        const auto path = binding.launchUrl.find("/api/");
        return path == std::string::npos ? "/missing-launch-url" : binding.launchUrl.substr(path);
    }

    httplib::Result get(const std::string &target, const httplib::Headers &headers = {}) const {
        return httplib::Client("127.0.0.1", binding.port).Get(target, headers);
    }

    httplib::Result logout(const httplib::Headers &headers) const {
        return httplib::Client("127.0.0.1", binding.port)
            .Post("/api/session/logout", headers, "", "application/json");
    }

    // Redeems the startup secret and returns the headers of a signed-in browser.
    httplib::Headers signIn() const {
        const auto response = get(launchTarget());
        const auto cookie = response ? response->get_header_value("Set-Cookie") : "";
        return {{"Cookie", "theme=dark; " + cookie.substr(0, cookie.find(';'))}};
    }

    std::string cookieName() const { return "webv_session_" + std::to_string(binding.port); }

    std::unique_ptr<webv::api::HttpServer> server;
    webv::api::ServerBinding binding{};
};

TEST_F(SessionBoundary, LaunchUrlUsesTheBoundOriginByDefault) {
    const auto prefix =
        "http://127.0.0.1:" + std::to_string(binding.port) + "/api/session/launch?secret=";

    ASSERT_EQ(binding.launchUrl.rfind(prefix, 0), 0U);
    // 256 random bits in hexadecimal.
    EXPECT_EQ(binding.launchUrl.size(), prefix.size() + 64);
}

TEST_F(SessionBoundary, EveryStartHasItsOwnSecret) {
    const auto first = launchTarget();
    start({});

    EXPECT_NE(first, launchTarget());
}

TEST_F(SessionBoundary, ProtectedRoutesNeedACookie) {
    const auto response = get(protectedRoute);

    ASSERT_TRUE(response);
    EXPECT_EQ(response->status, 401);
    EXPECT_NE(response->get_header_value("Content-Type").find("application/json"),
              std::string::npos);
    EXPECT_EQ(errorCode(response->body), "unauthorized");
}

TEST_F(SessionBoundary, AMadeUpCookieIsRejected) {
    const auto signedIn = signIn();
    const auto response = get(protectedRoute, {{"Cookie", cookieName() + "=0123"}});

    ASSERT_TRUE(response);
    EXPECT_EQ(response->status, 401);
}

TEST_F(SessionBoundary, HealthAndThePageNeedNoSession) {
    const auto health = get("/api/health");
    const auto page = get("/");

    ASSERT_TRUE(health);
    EXPECT_EQ(health->status, 200);
    ASSERT_TRUE(page);
    EXPECT_EQ(page->status, 200);
}

TEST_F(SessionBoundary, LaunchSetsTheCookieAndRedirectsToACleanUrl) {
    const auto response = get(launchTarget());

    ASSERT_TRUE(response);
    EXPECT_EQ(response->status, 303);
    EXPECT_EQ(response->get_header_value("Location"), "/");
    EXPECT_EQ(response->get_header_value("Cache-Control"), "no-store");
    const auto cookie = response->get_header_value("Set-Cookie");
    EXPECT_EQ(cookie.rfind(cookieName() + "=", 0), 0U) << cookie;
    EXPECT_NE(cookie.find("; HttpOnly"), std::string::npos) << cookie;
    EXPECT_NE(cookie.find("; SameSite=Strict"), std::string::npos) << cookie;
    EXPECT_NE(cookie.find("; Path=/"), std::string::npos) << cookie;
    // The session ID is not the secret, which was shown in a terminal.
    const auto secret = binding.launchUrl.substr(binding.launchUrl.find('=') + 1);
    EXPECT_EQ(cookie.find(secret), std::string::npos);
}

TEST_F(SessionBoundary, TheCookieOpensProtectedRoutes) {
    const auto response = get(protectedRoute, signIn());

    ASSERT_TRUE(response);
    EXPECT_EQ(response->status, 404);  // past the session check, and no such route
}

TEST_F(SessionBoundary, AWrongOrMissingSecretCreatesNoSession) {
    for (const auto *target : {"/api/session/launch?secret=wrong", "/api/session/launch"}) {
        const auto response = get(target);

        ASSERT_TRUE(response);
        EXPECT_EQ(response->status, 401) << target;
        EXPECT_FALSE(response->has_header("Set-Cookie")) << target;
        EXPECT_EQ(errorCode(response->body), "unauthorized") << target;
    }
}

TEST_F(SessionBoundary, TheSecretWorksOnce) {
    const auto signedIn = signIn();
    const auto second = get(launchTarget());
    const auto stillSignedIn = get(protectedRoute, signedIn);

    ASSERT_TRUE(second);
    EXPECT_EQ(second->status, 401);
    EXPECT_FALSE(second->has_header("Set-Cookie"));
    ASSERT_TRUE(stillSignedIn);
    EXPECT_EQ(stillSignedIn->status, 404);
}

TEST_F(SessionBoundary, LogoutRevokesTheSessionAndClearsTheCookie) {
    const auto signedIn = signIn();
    const auto response = logout(signedIn);
    const auto afterwards = get(protectedRoute, signedIn);

    ASSERT_TRUE(response);
    EXPECT_EQ(response->status, 204);
    const auto cookie = response->get_header_value("Set-Cookie");
    EXPECT_EQ(cookie.rfind(cookieName() + "=;", 0), 0U) << cookie;
    EXPECT_NE(cookie.find("; Max-Age=0"), std::string::npos) << cookie;
    ASSERT_TRUE(afterwards);
    EXPECT_EQ(afterwards->status, 401);
}

TEST_F(SessionBoundary, LogoutNeedsASession) {
    const auto signedIn = signIn();
    const auto response = logout({});
    const auto stillSignedIn = get(protectedRoute, signedIn);

    ASSERT_TRUE(response);
    EXPECT_EQ(response->status, 401);
    ASSERT_TRUE(stillSignedIn);
    EXPECT_EQ(stillSignedIn->status, 404);
}

TEST_F(SessionBoundary, AForeignHostIsRejectedOnEveryRoute) {
    const auto port = std::to_string(binding.port);
    const auto signedIn = signIn();
    for (const auto &host :
         {std::string("evil.example"), "evil.example:" + port, std::string("127.0.0.1"),
          std::string("127.0.0.1:1"), "127.0.0.1:" + port + ".evil.example"}) {
        for (const auto *target : {"/", "/api/health", protectedRoute}) {
            auto headers = signedIn;
            headers.emplace("Host", host);
            const auto response = get(target, headers);

            ASSERT_TRUE(response);
            EXPECT_EQ(response->status, 403) << host << target;
            EXPECT_EQ(errorCode(response->body), "forbidden") << host << target;
        }
    }
}

TEST_F(SessionBoundary, AForeignHostCannotUseUpTheSecret) {
    const auto foreign = get(launchTarget(), {{"Host", "evil.example"}});
    const auto own = get(launchTarget());

    ASSERT_TRUE(foreign);
    EXPECT_EQ(foreign->status, 403);
    ASSERT_TRUE(own);
    EXPECT_EQ(own->status, 303);
}

TEST_F(SessionBoundary, ThePublicBaseUrlSetsTheLaunchUrlHostAndCookieName) {
    start({.publicBaseUrl = "http://LocalHost:9999/"});

    EXPECT_EQ(binding.launchUrl.rfind("http://localhost:9999/api/session/launch?secret=", 0), 0U)
        << binding.launchUrl;
    const auto response = get(launchTarget(), {{"Host", "localhost:9999"}});
    ASSERT_TRUE(response);
    EXPECT_EQ(response->status, 303);
    EXPECT_EQ(response->get_header_value("Set-Cookie").rfind("webv_session_9999=", 0), 0U);
}

TEST_F(SessionBoundary, ThePublicAndTheBoundHostAreBothAllowed) {
    start({.publicBaseUrl = "http://localhost:9999"});

    for (const auto &host : {std::string("localhost:9999"), std::string("LOCALHOST:9999"),
                             "127.0.0.1:" + std::to_string(binding.port)}) {
        const auto response = get("/api/health", {{"Host", host}});
        ASSERT_TRUE(response);
        EXPECT_EQ(response->status, 200) << host;
    }
}

// Browsers leave the default port out of the Host header.
TEST_F(SessionBoundary, ThePublicBaseUrlMayUseADefaultPort) {
    start({.publicBaseUrl = "http://localhost"});

    const auto response = get(launchTarget(), {{"Host", "localhost"}});
    ASSERT_TRUE(response);
    EXPECT_EQ(response->status, 303);
    EXPECT_EQ(response->get_header_value("Set-Cookie").rfind("webv_session_80=", 0), 0U);
}

// The container binds every interface, and its health check uses loopback.
TEST_F(SessionBoundary, AWildcardBindIsReachedThroughLoopback) {
    start({.bindAddress = "0.0.0.0"});
    const auto loopback = "127.0.0.1:" + std::to_string(binding.port);
    const auto wildcard = "0.0.0.0:" + std::to_string(binding.port);

    const auto allowed = get("/api/health", {{"Host", loopback}});
    const auto rejected = get("/api/health", {{"Host", wildcard}});

    EXPECT_EQ(binding.launchUrl.rfind("http://" + loopback + "/", 0), 0U) << binding.launchUrl;
    ASSERT_TRUE(allowed);
    EXPECT_EQ(allowed->status, 200);
    ASSERT_TRUE(rejected);
    EXPECT_EQ(rejected->status, 403);
}

TEST(PublicBaseUrl, StopsTheStartWhenItIsNotAnOrigin) {
    for (const auto *url :
         {"127.0.0.1:7080", "ftp://127.0.0.1", "http://", "http://:7080", "http://127.0.0.1:0",
          "http://127.0.0.1:99999", "http://127.0.0.1:", "http://127.0.0.1:7080/app",
          "http://user@127.0.0.1", "http://127.0.0.1?x", "http://[::1", "http://a b"}) {
        webv::api::HttpServer server{webv::api::CliOptions{.publicBaseUrl = url}};
        const auto started = server.start();

        ASSERT_TRUE(std::holds_alternative<webv::api::StartError>(started)) << url;
        EXPECT_NE(std::get<webv::api::StartError>(started).message.find("--public-base-url"),
                  std::string::npos);
    }
}

TEST(PublicBaseUrl, MayBeAnIpv6Address) {
    webv::api::HttpServer server{webv::api::CliOptions{.publicBaseUrl = "http://[::1]:7080"}};
    const auto started = server.start();

    ASSERT_TRUE(std::holds_alternative<webv::api::ServerBinding>(started));
    const auto &launchUrl = std::get<webv::api::ServerBinding>(started).launchUrl;
    EXPECT_EQ(launchUrl.rfind("http://[::1]:7080/api/session/launch?secret=", 0), 0U) << launchUrl;
}

}  // namespace

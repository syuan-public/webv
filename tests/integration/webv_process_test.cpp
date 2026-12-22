// Runs the built webv executable as a child process, on Linux and Windows.
#include "integration/webv_process.hpp"

#include "core/version.hpp"

#include <gtest/gtest.h>
#include <httplib.h>
#include <nlohmann/json.hpp>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <system_error>

namespace {

using webv::test::WebvProcess;

// The port in "webv <version> listening on http://<host>:<port>", or 0.
std::uint16_t listeningPort(const std::string &line, const std::string &host) {
    const std::string prefix = "webv " + std::string(webv::core::version())
        + " listening on http://" + host + ":";
    if (line.rfind(prefix, 0) != 0) {
        return 0;
    }
    return static_cast<std::uint16_t>(std::stoi(line.substr(prefix.size())));
}

TEST(WebvProcess, ServesHealthAndTheDevelopmentPage) {
    WebvProcess webv({"--no-browser", "--resource-root", WEBV_DEV_RESOURCE_ROOT});
    const auto line = webv.readLine();
    const auto port = listeningPort(line, "127.0.0.1");
    ASSERT_NE(port, 0) << line;

    httplib::Client client("127.0.0.1", port);
    const auto health = client.Get("/api/health");
    const auto page = client.Get("/");

    ASSERT_TRUE(health);
    EXPECT_EQ(health->status, 200);
    ASSERT_TRUE(page);
    EXPECT_EQ(page->status, 200);
}

TEST(WebvProcess, ExitsWithAnErrorWhenThePortIsTaken) {
    WebvProcess first({"--no-browser"});
    const auto port = listeningPort(first.readLine(), "127.0.0.1");
    ASSERT_NE(port, 0);

    WebvProcess second({"--no-browser", "--port", std::to_string(port)});

    EXPECT_EQ(second.readLine(),
              "webv: cannot listen on 127.0.0.1 port " + std::to_string(port));
    EXPECT_EQ(second.exitCode(), 1);
}

TEST(WebvProcess, ListensOnTheRequestedPort) {
    // Take a free port from the system, then release it for the second run.
    std::uint16_t port = 0;
    {
        WebvProcess probe({"--no-browser"});
        port = listeningPort(probe.readLine(), "127.0.0.1");
    }
    ASSERT_NE(port, 0);

    WebvProcess webv({"--no-browser", "--port", std::to_string(port)});
    const auto line = webv.readLine();

    ASSERT_EQ(listeningPort(line, "127.0.0.1"), port) << line;
    EXPECT_TRUE(httplib::Client("127.0.0.1", port).Get("/api/health"));
}

// 203.0.113.1 is reserved for documentation, so no interface has it.
TEST(WebvProcess, ExitsWithAnErrorWhenTheAddressCannotBeBound) {
    WebvProcess webv({"--no-browser", "--bind", "203.0.113.1"});

    EXPECT_EQ(webv.readLine(), "webv: cannot listen on 203.0.113.1 port 0");
    EXPECT_EQ(webv.exitCode(), 1);
}

// Linux and Windows route all of 127.0.0.0/8 to the loopback interface.
TEST(WebvProcess, ListensOnlyOnTheBindAddress) {
    WebvProcess webv({"--no-browser", "--bind", "127.0.0.2"});
    const auto line = webv.readLine();
    const auto port = listeningPort(line, "127.0.0.2");
    ASSERT_NE(port, 0) << line;

    httplib::Client bound("127.0.0.2", port);
    httplib::Client other("127.0.0.1", port);

    EXPECT_TRUE(bound.Get("/api/health"));
    EXPECT_FALSE(other.Get("/api/health"));
}

#ifndef _WIN32
// Linux only: Windows has no address space limit to inherit.
// A page too large for the child's memory limit makes the handler throw.
TEST(WebvProcess, AnswersInternalErrorWhenAHandlerThrows) {
#ifdef __SANITIZE_ADDRESS__
    GTEST_SKIP() << "AddressSanitizer cannot run under an address space limit";
#endif
    const auto root = std::filesystem::temp_directory_path()
        / ("webv-process-" + std::to_string(std::random_device{}()));
    ASSERT_TRUE(std::filesystem::create_directories(root));
    std::ofstream(root / "index.html").put('x');
    std::filesystem::resize_file(root / "index.html", std::uintmax_t{4} << 30);  // sparse

    {
        WebvProcess webv({"--no-browser", "--resource-root", root.string()},
                         rlim_t{256} << 20);
        const auto port = listeningPort(webv.readLine(), "127.0.0.1");
        EXPECT_NE(port, 0);

        httplib::Client client("127.0.0.1", port);
        client.set_read_timeout(30);
        const auto response = client.Get("/");

        EXPECT_TRUE(response);
        if (response) {
            EXPECT_EQ(response->status, 500);
            const auto body = nlohmann::json::parse(response->body, nullptr, false);
            const nlohmann::json expected{{"error",
                                           {{"code", "internal_error"},
                                            {"message", "Unexpected failure."},
                                            {"details", nlohmann::json::object()}}}};
            EXPECT_EQ(body, expected);
            EXPECT_EQ(webv.readLine(), "webv: internal_error while handling a request");
            // The server outlives the failed request.
            EXPECT_TRUE(client.Get("/api/health"));
        }
    }
    std::error_code ignored;
    std::filesystem::remove_all(root, ignored);
}
#endif

}  // namespace

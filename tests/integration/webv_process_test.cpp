// Runs the built webv executable as a child process. Linux only.
#include "core/version.hpp"

#include <gtest/gtest.h>
#include <httplib.h>
#include <nlohmann/json.hpp>

#include <poll.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

#include <csignal>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <system_error>
#include <vector>

namespace {

// Standard output and error arrive on one pipe. A non-zero addressSpaceLimit
// caps the child's memory.
class WebvProcess {
  public:
    explicit WebvProcess(std::vector<std::string> arguments, rlim_t addressSpaceLimit = 0) {
        arguments.insert(arguments.begin(), WEBV_EXECUTABLE_PATH);
        std::vector<char *> argv;
        for (auto &argument : arguments) {
            argv.push_back(argument.data());
        }
        argv.push_back(nullptr);

        int ends[2];
        if (pipe(ends) != 0) {
            return;
        }
        pid_ = fork();
        if (pid_ == 0) {
            if (addressSpaceLimit != 0) {
                const rlimit limit{addressSpaceLimit, addressSpaceLimit};
                setrlimit(RLIMIT_AS, &limit);
            }
            dup2(ends[1], STDOUT_FILENO);
            dup2(ends[1], STDERR_FILENO);
            close(ends[0]);
            close(ends[1]);
            execv(argv.front(), argv.data());
            _exit(127);
        }
        close(ends[1]);
        output_ = ends[0];
    }

    WebvProcess(const WebvProcess &) = delete;
    WebvProcess &operator=(const WebvProcess &) = delete;

    ~WebvProcess() {
        if (pid_ > 0) {
            kill(pid_, SIGKILL);
            waitpid(pid_, nullptr, 0);
        }
        if (output_ >= 0) {
            close(output_);
        }
    }

    // Empty when the child closes its output or stays silent for ten seconds.
    std::string readLine() {
        std::string line;
        char next = 0;
        pollfd waiting{output_, POLLIN, 0};
        while (poll(&waiting, 1, 10000) > 0 && read(output_, &next, 1) == 1) {
            if (next == '\n') {
                return line;
            }
            line += next;
        }
        return {};
    }

    // Only for a child that exits by itself; -1 if it was killed by a signal.
    int exitCode() {
        int status = 0;
        const pid_t waited = waitpid(pid_, &status, 0);
        pid_ = -1;
        return waited > 0 && WIFEXITED(status) ? WEXITSTATUS(status) : -1;
    }

  private:
    pid_t pid_ = -1;
    int output_ = -1;
};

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

// Linux routes all of 127.0.0.0/8 to the loopback interface.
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

}  // namespace

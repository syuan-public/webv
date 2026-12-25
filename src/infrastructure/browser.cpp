#include "infrastructure/browser.hpp"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>

#include <cstdint>
#else
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include <array>
#include <chrono>
#include <optional>
#include <thread>
#endif

namespace webv::infrastructure {

#ifdef _WIN32

bool openBrowser(const std::string &url) {
    const auto result =
        ShellExecuteA(nullptr, "open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    // A value above 32 means success; it is not a real handle.
    return reinterpret_cast<std::intptr_t>(result) > 32;
}

#else

namespace {

// Without output: the launcher's error messages repeat the URL and its secret.
std::optional<pid_t> startLauncher(const std::string &url) {
    // posix_spawnp takes arguments that are not const.
    std::string program = "xdg-open";
    std::string target = url;
    const std::array<char *, 3> arguments{program.data(), target.data(), nullptr};
    posix_spawn_file_actions_t actions;
    if (posix_spawn_file_actions_init(&actions) != 0) {
        return std::nullopt;
    }
    pid_t child = 0;
    const bool started =
        posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO, "/dev/null", O_WRONLY, 0) == 0
        && posix_spawn_file_actions_adddup2(&actions, STDOUT_FILENO, STDERR_FILENO) == 0
        && posix_spawnp(&child, program.c_str(), &actions, nullptr, arguments.data(), environ) == 0;
    posix_spawn_file_actions_destroy(&actions);
    return started ? std::optional(child) : std::nullopt;
}

}  // namespace

bool openBrowser(const std::string &url) {
    const auto child = startLauncher(url);
    if (!child) {
        return false;
    }
    // The launcher reports a missing browser within moments. One that keeps
    // running has become the browser.
    for (int i = 0; i < 40; ++i) {
        int status = 0;
        if (waitpid(*child, &status, WNOHANG) == *child) {
            return WIFEXITED(status) && WEXITSTATUS(status) == 0;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return true;
}

#endif

}  // namespace webv::infrastructure

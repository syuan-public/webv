// Starts the built webv executable as a child process and reads its output.
#pragma once

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <poll.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

#include <csignal>
#endif

#include <string>
#include <vector>

namespace webv::test {

#ifdef _WIN32

// The memory limit is POSIX only, so this version does not take one.
class WebvProcess {
  public:
    explicit WebvProcess(const std::vector<std::string> &arguments) {
        // No argument in these tests contains a quote or ends in a backslash.
        std::string command = "\"" WEBV_EXECUTABLE_PATH "\"";
        for (const auto &argument : arguments) {
            command += " \"" + argument + "\"";
        }

        SECURITY_ATTRIBUTES inheritable{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
        HANDLE writeEnd = nullptr;
        if (!CreatePipe(&output_, &writeEnd, &inheritable, 0)) {
            return;
        }
        SetHandleInformation(output_, HANDLE_FLAG_INHERIT, 0);

        STARTUPINFOA startup{};
        startup.cb = sizeof(startup);
        startup.dwFlags = STARTF_USESTDHANDLES;
        startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
        startup.hStdOutput = writeEnd;
        startup.hStdError = writeEnd;
        PROCESS_INFORMATION started{};
        if (CreateProcessA(nullptr, command.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr,
                           &startup, &started)) {
            CloseHandle(started.hThread);
            process_ = started.hProcess;
        }
        CloseHandle(writeEnd);
    }

    WebvProcess(const WebvProcess &) = delete;
    WebvProcess &operator=(const WebvProcess &) = delete;

    ~WebvProcess() {
        if (process_ != nullptr) {
            TerminateProcess(process_, 1);
            WaitForSingleObject(process_, INFINITE);
            CloseHandle(process_);
        }
        if (output_ != nullptr) {
            CloseHandle(output_);
        }
    }

    // Empty when the child closes its output or stays silent for ten seconds.
    std::string readLine() {
        std::string line;
        char next = 0;
        DWORD count = 0;
        while (waitForOutput() && ReadFile(output_, &next, 1, &count, nullptr) && count == 1) {
            if (next == '\n') {
                // Text-mode streams write "\r\n" on Windows.
                if (!line.empty() && line.back() == '\r') {
                    line.pop_back();
                }
                return line;
            }
            line += next;
        }
        return {};
    }

    // Only for a child that exits by itself; -1 if it does not within ten seconds.
    int exitCode() {
        DWORD code = 0;
        if (WaitForSingleObject(process_, 10000) != WAIT_OBJECT_0
            || !GetExitCodeProcess(process_, &code)) {
            return -1;
        }
        return static_cast<int>(code);
    }

    // Stops the child and returns the output that was not read yet.
    std::string stopAndReadRest() {
        TerminateProcess(process_, 1);
        WaitForSingleObject(process_, INFINITE);
        std::string rest;
        char next = 0;
        DWORD count = 0;
        while (ReadFile(output_, &next, 1, &count, nullptr) && count == 1) {
            rest += next;
        }
        return rest;
    }

  private:
    // An anonymous pipe has no timed read, so poll it.
    bool waitForOutput() {
        const auto deadline = GetTickCount64() + 10000;
        DWORD available = 0;
        while (PeekNamedPipe(output_, nullptr, 0, nullptr, &available, nullptr)) {
            if (available > 0) {
                return true;
            }
            if (GetTickCount64() >= deadline) {
                return false;
            }
            Sleep(10);
        }
        return false;
    }

    HANDLE process_ = nullptr;
    HANDLE output_ = nullptr;
};

#else

// Standard output and error arrive on one pipe. A non-zero addressSpaceLimit
// caps the child's memory.
class WebvProcess {
  public:
    explicit WebvProcess(std::vector<std::string> arguments, rlim_t addressSpaceLimit = 0) {
        arguments.insert(arguments.begin(), WEBV_EXECUTABLE_PATH);
        std::vector<char *> argv;
        argv.reserve(arguments.size() + 1);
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

    // Stops the child and returns the output that was not read yet.
    std::string stopAndReadRest() {
        kill(pid_, SIGKILL);
        waitpid(pid_, nullptr, 0);
        pid_ = -1;
        std::string rest;
        char next = 0;
        while (read(output_, &next, 1) == 1) {
            rest += next;
        }
        return rest;
    }

  private:
    pid_t pid_ = -1;
    int output_ = -1;
};

#endif

}  // namespace webv::test

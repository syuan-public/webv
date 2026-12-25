#pragma once

#include "webv/core/export.h"

#include <chrono>
#include <cstdint>
#include <mutex>
#include <string>
#include <string_view>

namespace webv::api {

struct SessionTokens {
    std::string startupSecret = "";
    std::string sessionId = "";
};

// The one session of a service run (ADR 0008). The startup secret works once, so
// there is never a second session to keep. Thread-safe: request threads share it.
class SessionStore {
  public:
    using TimePoint = std::chrono::steady_clock::time_point;
    static constexpr std::chrono::seconds secretLifetime{300};

    WEBV_CORE_EXPORT SessionStore(SessionTokens tokens, TimePoint startedAt);

    // Starts the session, if the secret is right, unused, and not expired.
    WEBV_CORE_EXPORT bool redeem(std::string_view startupSecret, TimePoint now);
    WEBV_CORE_EXPORT bool isAuthenticated(std::string_view sessionId) const;
    WEBV_CORE_EXPORT void revoke();

    // Send it only to the client that redeemed the startup secret.
    const std::string &sessionId() const { return tokens_.sessionId; }

  private:
    enum class State : std::uint8_t { waiting, active, revoked };

    const SessionTokens tokens_;
    const TimePoint startedAt_;
    mutable std::mutex mutex_;
    State state_ = State::waiting;
};

}  // namespace webv::api

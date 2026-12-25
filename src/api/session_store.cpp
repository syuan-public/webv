#include "api/session_store.hpp"

#include <cstddef>
#include <utility>

namespace webv::api {
namespace {

// Takes the same time wherever the first difference is.
bool constantTimeEquals(std::string_view supplied, std::string_view expected) {
    if (supplied.size() != expected.size()) {
        return false;
    }
    unsigned int difference = 0;
    for (std::size_t i = 0; i < expected.size(); ++i) {
        difference |= static_cast<unsigned char>(supplied[i])
            ^ static_cast<unsigned int>(static_cast<unsigned char>(expected[i]));
    }
    return difference == 0;
}

}  // namespace

SessionStore::SessionStore(SessionTokens tokens, TimePoint startedAt)
    : tokens_(std::move(tokens)), startedAt_(startedAt) {}

bool SessionStore::redeem(std::string_view startupSecret, TimePoint now) {
    const std::lock_guard lock(mutex_);
    if (state_ != State::waiting || now - startedAt_ >= secretLifetime
        || !constantTimeEquals(startupSecret, tokens_.startupSecret)) {
        return false;
    }
    state_ = State::active;
    return true;
}

bool SessionStore::isAuthenticated(std::string_view sessionId) const {
    const std::lock_guard lock(mutex_);
    return state_ == State::active && constantTimeEquals(sessionId, tokens_.sessionId);
}

void SessionStore::revoke() {
    const std::lock_guard lock(mutex_);
    state_ = State::revoked;
}

}  // namespace webv::api

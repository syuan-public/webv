#include "api/session_store.hpp"

#include <gtest/gtest.h>

#include <chrono>

namespace {

using namespace std::chrono_literals;

class SessionStoreTest : public ::testing::Test {
  protected:
    const webv::api::SessionStore::TimePoint startup{1h};
    webv::api::SessionStore store{{.startupSecret = "secret", .sessionId = "session"}, startup};
};

TEST_F(SessionStoreTest, HasNoSessionBeforeSecretIsRedeemed) {
    EXPECT_FALSE(store.isAuthenticated("session"));
}

TEST_F(SessionStoreTest, StartsSessionForRightSecret) {
    EXPECT_TRUE(store.redeem("secret", startup));

    EXPECT_TRUE(store.isAuthenticated("session"));
    EXPECT_FALSE(store.isAuthenticated("sessioN"));
    EXPECT_FALSE(store.isAuthenticated("session2"));
    EXPECT_FALSE(store.isAuthenticated(""));
}

TEST_F(SessionStoreTest, WrongSecretStartsNothingAndLeavesRightOneUsable) {
    EXPECT_FALSE(store.redeem("secreT", startup));
    EXPECT_FALSE(store.redeem("", startup));
    EXPECT_FALSE(store.isAuthenticated("session"));

    EXPECT_TRUE(store.redeem("secret", startup));
}

TEST_F(SessionStoreTest, SecretWorksOnce) {
    ASSERT_TRUE(store.redeem("secret", startup));

    EXPECT_FALSE(store.redeem("secret", startup));
    EXPECT_TRUE(store.isAuthenticated("session"));
}

TEST_F(SessionStoreTest, SecretWorksUntilItsLifetimeEnds) {
    EXPECT_TRUE(store.redeem("secret", startup + 300s - 1ms));
}

TEST_F(SessionStoreTest, SecretExpiresAfterFiveMinutes) {
    EXPECT_FALSE(store.redeem("secret", startup + 300s));
    EXPECT_FALSE(store.isAuthenticated("session"));
}

TEST_F(SessionStoreTest, RevokedSessionCannotBeStartedAgain) {
    ASSERT_TRUE(store.redeem("secret", startup));

    store.revoke();

    EXPECT_FALSE(store.isAuthenticated("session"));
    EXPECT_FALSE(store.redeem("secret", startup));
}

}  // namespace

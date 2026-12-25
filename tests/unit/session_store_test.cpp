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

TEST_F(SessionStoreTest, HasNoSessionBeforeTheSecretIsRedeemed) {
    EXPECT_FALSE(store.isAuthenticated("session"));
}

TEST_F(SessionStoreTest, StartsASessionForTheRightSecret) {
    EXPECT_TRUE(store.redeem("secret", startup));

    EXPECT_TRUE(store.isAuthenticated("session"));
    EXPECT_FALSE(store.isAuthenticated("sessioN"));
    EXPECT_FALSE(store.isAuthenticated("session2"));
    EXPECT_FALSE(store.isAuthenticated(""));
}

TEST_F(SessionStoreTest, AWrongSecretStartsNothingAndLeavesTheRightOneUsable) {
    EXPECT_FALSE(store.redeem("secreT", startup));
    EXPECT_FALSE(store.redeem("", startup));
    EXPECT_FALSE(store.isAuthenticated("session"));

    EXPECT_TRUE(store.redeem("secret", startup));
}

TEST_F(SessionStoreTest, TheSecretWorksOnce) {
    ASSERT_TRUE(store.redeem("secret", startup));

    EXPECT_FALSE(store.redeem("secret", startup));
    EXPECT_TRUE(store.isAuthenticated("session"));
}

TEST_F(SessionStoreTest, TheSecretWorksUntilItsLifetimeEnds) {
    EXPECT_TRUE(store.redeem("secret", startup + 300s - 1ms));
}

TEST_F(SessionStoreTest, TheSecretExpiresAfterFiveMinutes) {
    EXPECT_FALSE(store.redeem("secret", startup + 300s));
    EXPECT_FALSE(store.isAuthenticated("session"));
}

TEST_F(SessionStoreTest, ARevokedSessionCannotBeStartedAgain) {
    ASSERT_TRUE(store.redeem("secret", startup));

    store.revoke();

    EXPECT_FALSE(store.isAuthenticated("session"));
    EXPECT_FALSE(store.redeem("secret", startup));
}

}  // namespace

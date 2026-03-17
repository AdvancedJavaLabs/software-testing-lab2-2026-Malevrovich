#include <user_status_service.hpp>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <chrono>
#include <limits>
#include <memory>

// Mock class for UserAnalyticsService
class MockUserAnalyticsService : public UserAnalyticsService {
 public:
  MOCK_METHOD(long, GetTotalActivityTimeMinutes, (const std::string& user_id),
              (const, override));

  MOCK_METHOD(const std::vector<UserAnalyticsService::Session>*,
              GetUserSessions, (const std::string& user_id), (const, override));
};

class UserStatusServiceTest : public ::testing::Test {
 protected:
  std::unique_ptr<MockUserAnalyticsService> mock_analytics_service;
  std::unique_ptr<UserStatusService> user_status_service;

  void SetUp() override {
    mock_analytics_service = std::make_unique<MockUserAnalyticsService>();
    user_status_service =
        std::make_unique<UserStatusService>(*mock_analytics_service);
  }
};

// Test getUserStatus() method for "Inactive" branch (< 60 minutes)
TEST_F(UserStatusServiceTest, GetUserStatus_Inactive) {
  const std::string user_id = "user_inactive";
  const long activity_time = 30;  // Less than 60

  EXPECT_CALL(*mock_analytics_service, GetTotalActivityTimeMinutes(user_id))
      .WillOnce(::testing::Return(activity_time));

  std::string status = user_status_service->GetUserStatus(user_id);

  EXPECT_EQ(status, "Inactive");
}

// Test getUserStatus() method for "Active" branch (60-119 minutes)
TEST_F(UserStatusServiceTest, GetUserStatus_Active) {
  const std::string user_id = "user_active";
  const long activity_time = 90;  // Between 60 and 119

  EXPECT_CALL(*mock_analytics_service, GetTotalActivityTimeMinutes(user_id))
      .WillOnce(::testing::Return(activity_time));

  std::string status = user_status_service->GetUserStatus(user_id);

  EXPECT_EQ(status, "Active");
}

// Test getUserStatus() method for "Highly active" branch (>= 120 minutes)
TEST_F(UserStatusServiceTest, GetUserStatus_HighlyActive) {
  const std::string user_id = "user_highly_active";
  const long activity_time = 150;  // 120 or more

  EXPECT_CALL(*mock_analytics_service, GetTotalActivityTimeMinutes(user_id))
      .WillOnce(::testing::Return(activity_time));

  std::string status = user_status_service->GetUserStatus(user_id);

  EXPECT_EQ(status, "Highly active");
}

// Test getUserStatus() with boundary value (exactly 60 minutes - should be
// Active)
TEST_F(UserStatusServiceTest, GetUserStatus_Boundary60) {
  const std::string user_id = "user_boundary_60";
  const long activity_time = 60;

  EXPECT_CALL(*mock_analytics_service, GetTotalActivityTimeMinutes(user_id))
      .WillOnce(::testing::Return(activity_time));

  std::string status = user_status_service->GetUserStatus(user_id);

  EXPECT_EQ(status, "Active");
}

// Test getUserStatus() with boundary value (exactly 120 minutes - should be
// Highly active)
TEST_F(UserStatusServiceTest, GetUserStatus_Boundary120) {
  const std::string user_id = "user_boundary_120";
  const long activity_time = 120;

  EXPECT_CALL(*mock_analytics_service, GetTotalActivityTimeMinutes(user_id))
      .WillOnce(::testing::Return(activity_time));

  std::string status = user_status_service->GetUserStatus(user_id);

  EXPECT_EQ(status, "Highly active");
}

// Test getUserLastSessionDate() with mocked GetUserSessions()
TEST_F(UserStatusServiceTest, GetUserLastSessionDate_Success) {
  const std::string user_id = "user_with_sessions";

  // Create sessions vector with test data
  std::vector<UserAnalyticsService::Session> sessions;

  // Create time points for testing
  auto login_time1 =
      std::chrono::system_clock::from_time_t(1609459200);  // 2021-01-01
  auto logout_time1 =
      std::chrono::system_clock::from_time_t(1609462800);  // 2021-01-01
  auto login_time2 =
      std::chrono::system_clock::from_time_t(1609545600);  // 2021-01-02
  auto logout_time2 =
      std::chrono::system_clock::from_time_t(1609549200);  // 2021-01-02

  sessions.push_back(UserAnalyticsService::Session{login_time1, logout_time1});
  sessions.push_back(UserAnalyticsService::Session{login_time2, logout_time2});

  // Mock GetUserSessions to return a pointer to sessions
  EXPECT_CALL(*mock_analytics_service, GetUserSessions(user_id))
      .WillOnce(::testing::Return(&sessions));

  std::optional<std::string> result =
      user_status_service->GetUserLastSessionDate(user_id);

  ASSERT_TRUE(result.has_value());
  // Verify the date format (YYYY-MM-DD)
  EXPECT_EQ(result.value(), "2021-01-02");
}

// Test getUserLastSessionDate() when no sessions are found (should throw)
TEST_F(UserStatusServiceTest, GetUserLastSessionDate_NoSessions_Throws) {
  const std::string user_id = "user_no_sessions";

  // Mock GetUserSessions to return nullptr (no sessions)
  EXPECT_CALL(*mock_analytics_service, GetUserSessions(user_id))
      .WillOnce(::testing::Return(nullptr));

  EXPECT_THROW(user_status_service->GetUserLastSessionDate(user_id),
               std::runtime_error);
}

// Test getUserLastSessionDate() with empty sessions vector (should throw)
TEST_F(UserStatusServiceTest, GetUserLastSessionDate_EmptySessions_Throws) {
  const std::string user_id = "user_empty_sessions";

  std::vector<UserAnalyticsService::Session> empty_sessions;

  // Mock GetUserSessions to return pointer to empty vector
  EXPECT_CALL(*mock_analytics_service, GetUserSessions(user_id))
      .WillOnce(::testing::Return(&empty_sessions));

  EXPECT_THROW(user_status_service->GetUserLastSessionDate(user_id),
               std::runtime_error);
}

// Test that GetTotalActivityTimeMinutes is called exactly once per
// GetUserStatus call
TEST_F(UserStatusServiceTest, GetUserStatus_VerifyCallCount) {
  const std::string user_id = "user_verify_calls";

  EXPECT_CALL(*mock_analytics_service, GetTotalActivityTimeMinutes(user_id))
      .Times(2)
      .WillRepeatedly(::testing::Return(75));

  // First call
  user_status_service->GetUserStatus(user_id);
  // Second call
  user_status_service->GetUserStatus(user_id);

  // Verify was already called twice, matching our expectations
}

// Test that GetUserSessions is called exactly once per GetUserLastSessionDate
// call
TEST_F(UserStatusServiceTest, GetUserLastSessionDate_VerifyCallCount) {
  const std::string user_id = "user_verify_session_calls";

  std::vector<UserAnalyticsService::Session> sessions;
  auto logout_time = std::chrono::system_clock::from_time_t(1609459200);
  sessions.push_back(UserAnalyticsService::Session{logout_time, logout_time});

  EXPECT_CALL(*mock_analytics_service, GetUserSessions(user_id))
      .Times(1)
      .WillOnce(::testing::Return(&sessions));

  user_status_service->GetUserLastSessionDate(user_id);
}

// ============================================================================
// BOUNDARY VALUE TESTS
// ============================================================================

// Test getUserStatus() with value just below "Active" threshold (59 minutes)
TEST_F(UserStatusServiceTest, GetUserStatus_Boundary59Minutes) {
  const std::string user_id = "user_boundary_59";
  const long activity_time = 59;  // Just below 60

  EXPECT_CALL(*mock_analytics_service, GetTotalActivityTimeMinutes(user_id))
      .WillOnce(::testing::Return(activity_time));

  std::string status = user_status_service->GetUserStatus(user_id);

  EXPECT_EQ(status, "Inactive");
}

// Test getUserStatus() with value just above "Active" threshold (61 minutes)
TEST_F(UserStatusServiceTest, GetUserStatus_Boundary61Minutes) {
  const std::string user_id = "user_boundary_61";
  const long activity_time = 61;  // Just above 60

  EXPECT_CALL(*mock_analytics_service, GetTotalActivityTimeMinutes(user_id))
      .WillOnce(::testing::Return(activity_time));

  std::string status = user_status_service->GetUserStatus(user_id);

  EXPECT_EQ(status, "Active");
}

// Test getUserStatus() with value just below "Highly active" threshold (119
// minutes)
TEST_F(UserStatusServiceTest, GetUserStatus_Boundary119Minutes) {
  const std::string user_id = "user_boundary_119";
  const long activity_time = 119;  // Just below 120

  EXPECT_CALL(*mock_analytics_service, GetTotalActivityTimeMinutes(user_id))
      .WillOnce(::testing::Return(activity_time));

  std::string status = user_status_service->GetUserStatus(user_id);

  EXPECT_EQ(status, "Active");
}

// Test getUserStatus() with value just above "Highly active" threshold (121
// minutes)
TEST_F(UserStatusServiceTest, GetUserStatus_Boundary121Minutes) {
  const std::string user_id = "user_boundary_121";
  const long activity_time = 121;  // Just above 120

  EXPECT_CALL(*mock_analytics_service, GetTotalActivityTimeMinutes(user_id))
      .WillOnce(::testing::Return(activity_time));

  std::string status = user_status_service->GetUserStatus(user_id);

  EXPECT_EQ(status, "Highly active");
}

// Test getUserStatus() with zero activity time
TEST_F(UserStatusServiceTest, GetUserStatus_ZeroActivity) {
  const std::string user_id = "user_zero_activity";
  const long activity_time = 0;

  EXPECT_CALL(*mock_analytics_service, GetTotalActivityTimeMinutes(user_id))
      .WillOnce(::testing::Return(activity_time));

  std::string status = user_status_service->GetUserStatus(user_id);

  EXPECT_EQ(status, "Inactive");
}

// ============================================================================
// EDGE CASES: NEGATIVE VALUES
// ============================================================================

// Test getUserStatus() with negative activity time (BUG CHECK)
TEST_F(UserStatusServiceTest, GetUserStatus_NegativeActivity) {
  const std::string user_id = "user_negative_activity";
  const long activity_time = -10;  // Invalid: negative activity

  EXPECT_CALL(*mock_analytics_service, GetTotalActivityTimeMinutes(user_id))
      .WillOnce(::testing::Return(activity_time));

  // NOTE: This test reveals if the code handles negative values
  // Expected: Should treat as "Inactive" or throw exception
  std::string status = user_status_service->GetUserStatus(user_id);
  EXPECT_EQ(status, "Inactive");  // Currently will be classified as Inactive
}

// ============================================================================
// EDGE CASES: EXTREME VALUES
// ============================================================================

// Test getUserStatus() with extremely large activity time
TEST_F(UserStatusServiceTest, GetUserStatus_ExtremelyLargeActivity) {
  const std::string user_id = "user_extreme_activity";
  const long activity_time = std::numeric_limits<long>::max();

  EXPECT_CALL(*mock_analytics_service, GetTotalActivityTimeMinutes(user_id))
      .WillOnce(::testing::Return(activity_time));

  std::string status = user_status_service->GetUserStatus(user_id);

  EXPECT_EQ(status, "Highly active");
}

// ============================================================================
// EDGE CASES: EMPTY USER ID
// ============================================================================

// Test getUserStatus() with empty user_id string
TEST_F(UserStatusServiceTest, GetUserStatus_EmptyUserID) {
  const std::string user_id = "";  // Empty user ID

  EXPECT_CALL(*mock_analytics_service, GetTotalActivityTimeMinutes(user_id))
      .WillOnce(::testing::Return(90L));

  std::string status = user_status_service->GetUserStatus(user_id);

  // Should still work - service should not validate user_id format
  EXPECT_EQ(status, "Active");
}

// Test getUserLastSessionDate() with empty user_id string
TEST_F(UserStatusServiceTest, GetUserLastSessionDate_EmptyUserID) {
  const std::string user_id = "";

  std::vector<UserAnalyticsService::Session> sessions;
  auto logout_time = std::chrono::system_clock::from_time_t(1609459200);
  sessions.push_back(UserAnalyticsService::Session{logout_time, logout_time});

  EXPECT_CALL(*mock_analytics_service, GetUserSessions(user_id))
      .WillOnce(::testing::Return(&sessions));

  std::optional<std::string> result =
      user_status_service->GetUserLastSessionDate(user_id);

  ASSERT_TRUE(result.has_value());
  EXPECT_EQ(result.value(), "2021-01-01");
}

// ============================================================================
// EDGE CASES: SESSION DATE FORMATTING
// ============================================================================

// Test getUserLastSessionDate() with epoch time (1970-01-01)
TEST_F(UserStatusServiceTest, GetUserLastSessionDate_EpochTime) {
  const std::string user_id = "user_epoch";

  std::vector<UserAnalyticsService::Session> sessions;
  auto logout_time = std::chrono::system_clock::from_time_t(0);  // 1970-01-01
  sessions.push_back(UserAnalyticsService::Session{logout_time, logout_time});

  EXPECT_CALL(*mock_analytics_service, GetUserSessions(user_id))
      .WillOnce(::testing::Return(&sessions));

  std::optional<std::string> result =
      user_status_service->GetUserLastSessionDate(user_id);

  ASSERT_TRUE(result.has_value());
  // Account for timezone differences - just check format
  EXPECT_THAT(result.value(),
              ::testing::MatchesRegex("^[0-9]{4}-[0-9]{2}-[0-9]{2}$"));
}

// Test getUserLastSessionDate() with future date
TEST_F(UserStatusServiceTest, GetUserLastSessionDate_FutureDate) {
  const std::string user_id = "user_future";

  std::vector<UserAnalyticsService::Session> sessions;
  // Timestamp for 2099-12-31
  auto logout_time = std::chrono::system_clock::from_time_t(4102444800);
  sessions.push_back(UserAnalyticsService::Session{logout_time, logout_time});

  EXPECT_CALL(*mock_analytics_service, GetUserSessions(user_id))
      .WillOnce(::testing::Return(&sessions));

  std::optional<std::string> result =
      user_status_service->GetUserLastSessionDate(user_id);

  ASSERT_TRUE(result.has_value());
  EXPECT_EQ(result.value(), "2099-12-31");
}

// ============================================================================
// EDGE CASES: MULTIPLE SESSIONS WITH EDGE CASES
// ============================================================================

// Test getUserLastSessionDate() returns the LAST (most recent) session
TEST_F(UserStatusServiceTest, GetUserLastSessionDate_MultipleSessionsOrder) {
  const std::string user_id = "user_multiple";

  std::vector<UserAnalyticsService::Session> sessions;
  auto time1 =
      std::chrono::system_clock::from_time_t(1609459200);  // 2021-01-01
  auto time2 =
      std::chrono::system_clock::from_time_t(1609545600);  // 2021-01-02
  auto time3 =
      std::chrono::system_clock::from_time_t(1609632000);  // 2021-01-03

  sessions.push_back(UserAnalyticsService::Session{time1, time1});
  sessions.push_back(UserAnalyticsService::Session{time2, time2});
  sessions.push_back(UserAnalyticsService::Session{time3, time3});

  EXPECT_CALL(*mock_analytics_service, GetUserSessions(user_id))
      .WillOnce(::testing::Return(&sessions));

  std::optional<std::string> result =
      user_status_service->GetUserLastSessionDate(user_id);

  ASSERT_TRUE(result.has_value());
  EXPECT_EQ(result.value(), "2021-01-03");
}

// Test getUserLastSessionDate() with single session
TEST_F(UserStatusServiceTest, GetUserLastSessionDate_SingleSession) {
  const std::string user_id = "user_single_session";

  std::vector<UserAnalyticsService::Session> sessions;
  auto logout_time =
      std::chrono::system_clock::from_time_t(1640995200);  // 2022-01-01
  sessions.push_back(UserAnalyticsService::Session{logout_time, logout_time});

  EXPECT_CALL(*mock_analytics_service, GetUserSessions(user_id))
      .WillOnce(::testing::Return(&sessions));

  std::optional<std::string> result =
      user_status_service->GetUserLastSessionDate(user_id);

  ASSERT_TRUE(result.has_value());
  EXPECT_EQ(result.value(), "2022-01-01");
}

// ============================================================================
// VERIFICATION TESTS: GMOCK METHOD CALL VERIFICATION
// ============================================================================

// Verify exact call sequence: method called with exact user_id
TEST_F(UserStatusServiceTest, GetUserStatus_ExactCallVerification) {
  const std::string user_id = "exact_user_123";

  EXPECT_CALL(*mock_analytics_service,
              GetTotalActivityTimeMinutes(::testing::Eq(user_id)))
      .Times(1)
      .WillOnce(::testing::Return(100L));

  user_status_service->GetUserStatus(user_id);
}

// Verify that wrong user_id doesn't match mock expectation
TEST_F(UserStatusServiceTest, GetUserStatus_CallWithDifferentUserID) {
  const std::string expected_user_id = "expected_user";
  const std::string actual_user_id = "different_user";

  EXPECT_CALL(*mock_analytics_service,
              GetTotalActivityTimeMinutes(expected_user_id))
      .Times(0);  // Should NOT be called with this ID

  // Call with different user_id - should not trigger the mock
  EXPECT_CALL(*mock_analytics_service,
              GetTotalActivityTimeMinutes(actual_user_id))
      .WillOnce(::testing::Return(100L));

  user_status_service->GetUserStatus(actual_user_id);
}

// ============================================================================
// REGRESSION TEST: Complex scenarios
// ============================================================================

// Test status transitions across boundaries
TEST_F(UserStatusServiceTest, GetUserStatus_TransitionsAcressAllBoundaries) {
  const std::vector<std::pair<long, std::string>> test_cases = {
      {0, "Inactive"},        {30, "Inactive"},        {59, "Inactive"},
      {60, "Active"},         {90, "Active"},          {119, "Active"},
      {120, "Highly active"}, {1000, "Highly active"},
  };

  for (const auto& [activity_time, expected_status] : test_cases) {
    const std::string user_id = "user_" + std::to_string(activity_time);

    EXPECT_CALL(*mock_analytics_service, GetTotalActivityTimeMinutes(user_id))
        .WillOnce(::testing::Return(activity_time));

    std::string status = user_status_service->GetUserStatus(user_id);

    EXPECT_EQ(status, expected_status)
        << "Failed for activity_time: " << activity_time;
  }
}

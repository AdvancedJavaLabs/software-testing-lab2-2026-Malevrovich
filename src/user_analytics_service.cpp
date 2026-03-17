#include <user_analytics_service.hpp>

#include <cstdio>
#include <ctime>
#include <stdexcept>

namespace {

// Helper function to get the number of days since Unix epoch for a given date
long GetDaysSinceEpoch(const std::tm& date) {
  // Using Zeller's congruence simplified approach - calculate days from epoch
  int y = date.tm_year + 1900;
  int m = date.tm_mon + 1;
  int d = date.tm_mday;

  // Adjust for Jan and Feb
  if (m < 3) {
    m += 12;
    y--;
  }

  // Calculate days using a formula
  long days = d + (153 * (m - 3) + 2) / 5 + 365 * y + y / 4 - y / 100 + y / 400;
  return days;
}

}  // namespace

bool UserAnalyticsService::RegisterUser(const std::string& user_id,
                                        const std::string& user_name) {
  if (users_.find(user_id) != users_.end()) {
    return false;
  }
  users_.emplace(user_id, User{user_id, user_name});
  return true;
}

bool UserAnalyticsService::RecordSession(
    const std::string& user_id,
    const std::chrono::system_clock::time_point& login_time,
    const std::chrono::system_clock::time_point& logout_time) {
  if (users_.find(user_id) == users_.end()) {
    return false;
  }
  // Баг: не проверяется, что login_time < logout_time
  sessions_[user_id].push_back(Session{login_time, logout_time});
  return true;
}

long UserAnalyticsService::GetTotalActivityTimeMinutes(
    const std::string& user_id) const {
  const auto it = sessions_.find(user_id);
  if (it == sessions_.end()) {
    return 0;
  }
  long total_minutes = 0;
  for (const auto& session : it->second) {
    const auto diff = std::chrono::duration_cast<std::chrono::minutes>(
        session.logout_time - session.login_time);
    total_minutes += diff.count();
  }
  return total_minutes;
}

std::vector<std::string> UserAnalyticsService::FindInactiveUsers(
    int days) const {
  std::vector<std::string> result;
  const auto now = std::chrono::system_clock::now();
  const auto now_time_t = std::chrono::system_clock::to_time_t(now);

  std::tm now_tm{};
  localtime_r(&now_time_t, &now_tm);
  const long today_days = GetDaysSinceEpoch(now_tm);

  for (const auto& [user_id, user_sessions] : sessions_) {
    if (user_sessions.empty()) continue;

    const auto& last_session = user_sessions.back();
    const auto logout_time_t =
        std::chrono::system_clock::to_time_t(last_session.logout_time);

    std::tm logout_tm{};
    localtime_r(&logout_time_t, &logout_tm);
    const long logout_days = GetDaysSinceEpoch(logout_tm);

    const long days_inactive = today_days - logout_days;
    if (days_inactive > days) {
      result.push_back(user_id);
    }
  }

  return result;
}

std::unordered_map<std::string, long>
UserAnalyticsService::GetMonthlyActivityMetric(const std::string& user_id,
                                               const YearMonth& month) const {
  const auto it = sessions_.find(user_id);
  if (it == sessions_.end()) {
    throw std::invalid_argument("No sessions found for user");
  }

  std::unordered_map<std::string, long> activity_by_day;

  for (const auto& session : it->second) {
    const auto& start = session.login_time;
    const auto tt = std::chrono::system_clock::to_time_t(start);
    std::tm tm{};
    localtime_r(&tt, &tm);
    const int year = tm.tm_year + 1900;
    const int month_index = tm.tm_mon + 1;

    if (year != month.year || month_index != month.month) continue;

    char buffer[11];
    std::snprintf(buffer, sizeof(buffer), "%04d-%02d-%02d", year, month_index,
                  tm.tm_mday);
    const std::string day_key{buffer};

    const auto minutes = std::chrono::duration_cast<std::chrono::minutes>(
                             session.logout_time - session.login_time)
                             .count();
    activity_by_day[day_key] += minutes;
  }

  return activity_by_day;
}

const UserAnalyticsService::User* UserAnalyticsService::GetUser(
    const std::string& user_id) const {
  const auto it = users_.find(user_id);
  if (it == users_.end()) return nullptr;
  return &it->second;
}

const std::vector<UserAnalyticsService::Session>*
UserAnalyticsService::GetUserSessions(const std::string& user_id) const {
  const auto it = sessions_.find(user_id);
  if (it == sessions_.end()) return nullptr;
  return &it->second;
}

#include <user_status_service.hpp>

#include <cstdio>
#include <ctime>
#include <stdexcept>

UserStatusService::UserStatusService(UserAnalyticsService& analytics_service)
    : analytics_service_(analytics_service) {}

std::string UserStatusService::GetUserStatus(const std::string& user_id) const {
  const auto total_activity =
      analytics_service_.GetTotalActivityTimeMinutes(user_id);

  if (total_activity < 60) {
    return "Inactive";
  } else if (total_activity < 120) {
    return "Active";
  } else {
    return "Highly active";
  }
}

std::optional<std::string> UserStatusService::GetUserLastSessionDate(
    const std::string& user_id) const {
  const auto* sessions = analytics_service_.GetUserSessions(user_id);
  if (!sessions || sessions->empty()) {
    throw std::runtime_error("No sessions found for user");
  }

  const auto& last_session = sessions->back();
  const auto logout_time = last_session.logout_time;

  const auto tt = std::chrono::system_clock::to_time_t(logout_time);
  std::tm tm{};
  localtime_r(&tt, &tm);

  char buffer[11];
  std::snprintf(buffer, sizeof(buffer), "%04d-%02d-%02d", tm.tm_year + 1900,
                tm.tm_mon + 1, tm.tm_mday);
  return std::string{buffer};
}

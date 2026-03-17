#pragma once

#include <optional>
#include <string>

#include <user_analytics_service.hpp>

class UserStatusService {
 public:
  explicit UserStatusService(UserAnalyticsService& analytics_service);

  std::string GetUserStatus(const std::string& user_id) const;

  std::optional<std::string> GetUserLastSessionDate(
      const std::string& user_id) const;

 private:
  UserAnalyticsService& analytics_service_;
};


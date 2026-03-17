#pragma once

#include <chrono>
#include <string>
#include <unordered_map>
#include <vector>

class UserAnalyticsService {
 public:
  struct User {
    std::string user_id;
    std::string user_name;
  };

  struct Session {
    std::chrono::system_clock::time_point login_time;
    std::chrono::system_clock::time_point logout_time;
  };

  struct YearMonth {
    int year;
    int month;
  };

  bool RegisterUser(const std::string& user_id,
                    const std::string& user_name);

  bool RecordSession(
      const std::string& user_id,
      const std::chrono::system_clock::time_point& login_time,
      const std::chrono::system_clock::time_point& logout_time);

  long GetTotalActivityTimeMinutes(const std::string& user_id) const;

  std::vector<std::string> FindInactiveUsers(int days) const;

  std::unordered_map<std::string, long> GetMonthlyActivityMetric(
      const std::string& user_id, const YearMonth& month) const;

  const User* GetUser(const std::string& user_id) const;

  const std::vector<Session>* GetUserSessions(
      const std::string& user_id) const;

 private:
  std::unordered_map<std::string, User> users_;
  std::unordered_map<std::string, std::vector<Session>> sessions_;
};


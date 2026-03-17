#pragma once

#include <chrono>
#include <string>
#include <unordered_map>
#include <vector>

class UserAnalyticsService {
 public:
  virtual ~UserAnalyticsService() = default;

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

  virtual bool RegisterUser(const std::string& user_id,
                            const std::string& user_name);

  virtual bool RecordSession(
      const std::string& user_id,
      const std::chrono::system_clock::time_point& login_time,
      const std::chrono::system_clock::time_point& logout_time);

  virtual long GetTotalActivityTimeMinutes(const std::string& user_id) const;

  virtual std::vector<std::string> FindInactiveUsers(int days) const;

  virtual std::unordered_map<std::string, long> GetMonthlyActivityMetric(
      const std::string& user_id, const YearMonth& month) const;

  virtual const User* GetUser(const std::string& user_id) const;

  virtual const std::vector<Session>* GetUserSessions(
      const std::string& user_id) const;

 private:
  std::unordered_map<std::string, User> users_;
  std::unordered_map<std::string, std::vector<Session>> sessions_;
};

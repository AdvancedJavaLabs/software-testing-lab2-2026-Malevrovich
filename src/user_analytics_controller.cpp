#include <user_analytics_controller.hpp>

#include <cctype>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>

#include <userver/formats/json.hpp>
#include <userver/http/content_type.hpp>

#include <user_analytics_service.hpp>

namespace user_analytics_detail {

std::chrono::system_clock::time_point ParseIsoLocalDateTime(
    const std::string& value) {
  std::tm tm{};
  std::istringstream ss(value);

  // Try to parse with fractional seconds first
  ss >> std::get_time(&tm, "%Y-%m-%dT%H:%M:%S");
  if (ss.fail()) {
    throw std::runtime_error("Invalid datetime format: " + value);
  }

  // Skip fractional seconds if present
  char c;
  if (ss.get(c) && c == '.') {
    while (ss.get(c) && std::isdigit(c)) {
      // Skip digits
    }
  }

  const auto tt = timegm(&tm);
  return std::chrono::system_clock::from_time_t(tt);
}

UserAnalyticsService::YearMonth ParseYearMonth(const std::string& value) {
  int year = 0;
  int month = 0;
  char dash = 0;
  std::istringstream ss(value);
  if (!(ss >> year >> dash >> month) || dash != '-' || month < 1 ||
      month > 12) {
    throw std::runtime_error("Invalid year-month format: " + value);
  }
  return UserAnalyticsService::YearMonth{year, month};
}

}  // namespace user_analytics_detail

void UserAnalyticsController::RegisterRoutes(
    userver::easy::HttpWith<>& http, UserAnalyticsService& analytics_service) {
  using userver::server::http::HttpRequest;
  using userver::server::http::HttpStatus;

  http.Post("/register", [&analytics_service](const HttpRequest& req) {
    const auto user_id = req.GetArg("userId");
    const auto user_name = req.GetArg("userName");
    if (user_id.empty() || user_name.empty()) {
      req.SetResponseStatus(HttpStatus::kBadRequest);
      return "Missing parameters";
    }
    const bool success = analytics_service.RegisterUser(user_id, user_name);
    return std::string("User registered: ") + (success ? "true" : "false");
  });

  http.Post("/recordSession", [&analytics_service](const HttpRequest& req) {
    const auto user_id = req.GetArg("userId");
    const auto login_time_str = req.GetArg("loginTime");
    const auto logout_time_str = req.GetArg("logoutTime");

    if (user_id.empty() || login_time_str.empty() || logout_time_str.empty()) {
      req.SetResponseStatus(HttpStatus::kBadRequest);
      return "Missing parameters";
    }

    try {
      const auto login_time =
          user_analytics_detail::ParseIsoLocalDateTime(login_time_str);
      const auto logout_time =
          user_analytics_detail::ParseIsoLocalDateTime(logout_time_str);

      const bool success =
          analytics_service.RecordSession(user_id, login_time, logout_time);
      if (success) {
        return "Session recorded";
      }
      req.SetResponseStatus(HttpStatus::kNotFound);
      return "User not found";
    } catch (const std::exception& ex) {
      req.SetResponseStatus(HttpStatus::kBadRequest);
      return std::string("Invalid data: ") + ex.what();
    }
  });

  http.Get("/totalActivity", [&analytics_service](const HttpRequest& req) {
    const auto user_id = req.GetArg("userId");
    if (user_id.empty()) {
      req.SetResponseStatus(HttpStatus::kBadRequest);
      return "Missing userId";
    }
    const auto minutes = analytics_service.GetTotalActivityTimeMinutes(user_id);
    return "Total activity: " + std::to_string(minutes) + " minutes";
  });

  http.Get("/inactiveUsers", [&analytics_service](const HttpRequest& req) {
    const auto days_str = req.GetArg("days");
    if (days_str.empty()) {
      req.SetResponseStatus(HttpStatus::kBadRequest);
      return "Missing days parameter";
    }
    try {
      const int days = std::stoi(days_str);
      const auto inactive_users = analytics_service.FindInactiveUsers(days);

      userver::formats::json::ValueBuilder builder(
          userver::formats::json::Type::kArray);
      for (const auto& user_id : inactive_users) {
        builder.PushBack(user_id);
      }
      const auto json_val = builder.ExtractValue();
      req.GetHttpResponse().SetContentType(
          userver::http::content_type::kApplicationJson);
      return userver::formats::json::ToString(json_val);
    } catch (const std::exception&) {
      req.SetResponseStatus(HttpStatus::kBadRequest);
      return "Invalid number format for days";
    }
  });

  http.Get("/monthlyActivity", [&analytics_service](const HttpRequest& req) {
    const auto user_id = req.GetArg("userId");
    const auto month_str = req.GetArg("month");
    if (user_id.empty() || month_str.empty()) {
      req.SetResponseStatus(HttpStatus::kBadRequest);
      return "Missing parameters";
    }
    try {
      const auto ym = user_analytics_detail::ParseYearMonth(month_str);
      const auto activity =
          analytics_service.GetMonthlyActivityMetric(user_id, ym);

      userver::formats::json::ValueBuilder builder(
          userver::formats::json::Type::kObject);
      for (const auto& [day, minutes] : activity) {
        builder[day] = minutes;
      }
      const auto json_val = builder.ExtractValue();
      req.GetHttpResponse().SetContentType(
          userver::http::content_type::kApplicationJson);
      return userver::formats::json::ToString(json_val);
    } catch (const std::exception& ex) {
      req.SetResponseStatus(HttpStatus::kBadRequest);
      return std::string("Invalid data: ") + ex.what();
    }
  });

  // Java-контроллер не предоставляет эндпоинты для статуса пользователя
  // и даты последней сессии, поэтому здесь мы их также не регистрируем,
  // чтобы C++-реализация соответствовала Java.
}

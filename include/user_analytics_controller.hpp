#pragma once

#include <userver/easy.hpp>

class UserAnalyticsService;

class UserAnalyticsController {
 public:
  static void RegisterRoutes(userver::easy::HttpWith<>& http,
                             UserAnalyticsService& analytics_service);
};


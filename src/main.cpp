#include <userver/utest/using_namespace_userver.hpp>  // Note: this is for the purposes of samples only

#include <userver/easy.hpp>

#include <user_analytics_controller.hpp>
#include <user_analytics_service.hpp>

int main(int argc, char* argv[]) {
  UserAnalyticsService analytics_service;

  auto http = easy::HttpWith<>(argc, argv);
  http.DefaultContentType(http::content_type::kTextPlain);

  UserAnalyticsController::RegisterRoutes(http, analytics_service);
}

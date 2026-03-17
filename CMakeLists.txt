cmake_minimum_required(VERSION 3.12...3.31)
project(userver_service CXX)

find_package(
    userver
    COMPONENTS easy
    REQUIRED
)
if(NOT userver_FOUND)
    # Tries TRY_DIR first, falls back to downloading userver from GitHub using CPM.
    download_userver(TRY_DIR third_party/userver)
endif()

add_executable(${PROJECT_NAME}
    "src/main.cpp"
    "src/user_analytics_service.cpp"
    "src/user_status_service.cpp"
    "src/user_analytics_controller.cpp"
)

target_include_directories(${PROJECT_NAME}
    PRIVATE
        "${PROJECT_SOURCE_DIR}/include"
)

target_link_libraries(${PROJECT_NAME} userver::easy)

# Add test target
add_executable(${PROJECT_NAME}_unittest
    "test/user_status_service_test.cpp"
    "src/user_analytics_service.cpp"
    "src/user_status_service.cpp"
)

target_include_directories(${PROJECT_NAME}_unittest
    PRIVATE
        "${PROJECT_SOURCE_DIR}/include"
)

target_link_libraries(${PROJECT_NAME}_unittest 
    PRIVATE
        userver::utest
        gmock
)

userver_testsuite_add_simple(DUMP_CONFIG True)
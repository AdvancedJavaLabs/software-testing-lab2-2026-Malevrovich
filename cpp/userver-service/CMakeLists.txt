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
 
add_executable(${PROJECT_NAME} "src/main.cpp")
target_link_libraries(${PROJECT_NAME} userver::easy)
 
userver_testsuite_add_simple(DUMP_CONFIG True)
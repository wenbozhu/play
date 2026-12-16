cmake_minimum_required(VERSION 3.20)
project(net_http_echo_server LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)
include(CTest)

find_package(Threads REQUIRED)
find_package(ZLIB REQUIRED)

# ------------------------------------------------------------------------------
# Abseil: prefer system package, fall back to FetchContent if unavailable
# ------------------------------------------------------------------------------
find_package(absl CONFIG QUIET)
if(NOT absl_FOUND)
  message(STATUS "System absl not found; fetching abseil-cpp via FetchContent")
  set(ABSL_PROPAGATE_CXX_STD ON CACHE BOOL "" FORCE)
  set(ABSL_BUILD_TESTING OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(
    absl
    GIT_REPOSITORY https://github.com/abseil/abseil-cpp.git
    GIT_TAG 20240116.2
    GIT_SHALLOW TRUE
  )
  FetchContent_MakeAvailable(absl)
endif()

# ------------------------------------------------------------------------------
# libevent: prefer pkg-config / system package, fall back to FetchContent
# ------------------------------------------------------------------------------
set(LIBEVENT_LINK_TARGETS "")
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
  pkg_check_modules(LIBEVENT_PKG QUIET IMPORTED_TARGET libevent libevent_pthreads)
  if(LIBEVENT_PKG_FOUND)
    set(LIBEVENT_LINK_TARGETS PkgConfig::LIBEVENT_PKG)
  endif()
endif()

if(NOT LIBEVENT_LINK_TARGETS)
  find_package(Libevent CONFIG QUIET COMPONENTS core extra pthreads)
  if(Libevent_FOUND)
    set(LIBEVENT_LINK_TARGETS libevent::core libevent::extra libevent::pthreads)
  endif()
endif()

if(NOT LIBEVENT_LINK_TARGETS)
  message(STATUS "System libevent not found; fetching libevent via FetchContent")
  set(EVENT__DISABLE_OPENSSL ON CACHE BOOL "" FORCE)
  set(EVENT__DISABLE_BENCHMARK ON CACHE BOOL "" FORCE)
  set(EVENT__DISABLE_TESTS ON CACHE BOOL "" FORCE)
  set(EVENT__DISABLE_REGRESS ON CACHE BOOL "" FORCE)
  set(EVENT__DISABLE_SAMPLES ON CACHE BOOL "" FORCE)
  FetchContent_Declare(
    libevent
    GIT_REPOSITORY https://github.com/libevent/libevent.git
    GIT_TAG release-2.1.12-stable
    GIT_SHALLOW TRUE
  )
  FetchContent_MakeAvailable(libevent)
  set(LIBEVENT_LINK_TARGETS event_core_static event_extra_static event_pthreads_static)
endif()

# ------------------------------------------------------------------------------
# google/net_http: fetch sources and build server library directly with CMake
# (google/net_http uses Bazel upstream and does not ship a CMakeLists.txt)
# ------------------------------------------------------------------------------
set(NET_HTTP_GIT_TAG "7a751b153669fd50d0c93fe8a7a3fbe4725b8a43" CACHE STRING
    "Git commit/tag of google/net_http to fetch")

FetchContent_Declare(
  net_http
  GIT_REPOSITORY https://github.com/google/net_http.git
  GIT_TAG ${NET_HTTP_GIT_TAG}
)
FetchContent_GetProperties(net_http)
if(NOT net_http_POPULATED)
  FetchContent_Populate(net_http)
endif()

add_library(net_http_server STATIC
  "${net_http_SOURCE_DIR}/net_http/public/header_names.cc"
  "${net_http_SOURCE_DIR}/net_http/internal/net_logging.cc"
  "${net_http_SOURCE_DIR}/net_http/compression/gzip_zlib.cc"
  "${net_http_SOURCE_DIR}/net_http/server/internal/evhttp_request.cc"
  "${net_http_SOURCE_DIR}/net_http/server/internal/evhttp_server.cc"
)

target_include_directories(net_http_server
  PUBLIC
    "${net_http_SOURCE_DIR}"
)

target_link_libraries(net_http_server
  PUBLIC
    absl::base
    absl::core_headers
    absl::log_severity
    absl::memory
    absl::strings
    absl::synchronization
    absl::time
    absl::span
    ${LIBEVENT_LINK_TARGETS}
    ZLIB::ZLIB
    Threads::Threads
)

# ------------------------------------------------------------------------------
# Embed web/index.html into a generated header so the binary is self-contained
# ------------------------------------------------------------------------------
set(ECHO_PAGE_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/web/index.html")
set(ECHO_PAGE_HEADER "${CMAKE_CURRENT_BINARY_DIR}/generated/echo_page_html.h")

add_custom_command(
  OUTPUT "${ECHO_PAGE_HEADER}"
  COMMAND ${CMAKE_COMMAND}
    -DINPUT_FILE="${ECHO_PAGE_SOURCE}"
    -DOUTPUT_FILE="${ECHO_PAGE_HEADER}"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed_html.cmake"
  DEPENDS
    "${ECHO_PAGE_SOURCE}"
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed_html.cmake"
  COMMENT "Embedding web/index.html into echo_page_html.h"
)

# ------------------------------------------------------------------------------
# Echo server executable
# ------------------------------------------------------------------------------
add_executable(echo_server
  src/main.cc
  "${ECHO_PAGE_HEADER}"
)

target_include_directories(echo_server
  PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_BINARY_DIR}/generated"
)

target_link_libraries(echo_server
  PRIVATE
    net_http_server
)

# ------------------------------------------------------------------------------
# Smoke test (run via `ctest --test-dir build --output-on-failure`)
# ------------------------------------------------------------------------------
if(BUILD_TESTING)
  find_program(BASH_EXECUTABLE bash)
  find_program(CURL_EXECUTABLE curl)
  if(BASH_EXECUTABLE AND CURL_EXECUTABLE)
    add_test(
      NAME echo_server_smoke_test
      COMMAND ${BASH_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/tests/smoke_test.sh"
              $<TARGET_FILE:echo_server>
    )
  endif()
endif()

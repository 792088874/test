cmake_minimum_required(VERSION 3.16)
project(CTSimulation VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC OFF)

# ── Dependencies ──────────────────────────────────────────────
# FetchContent for header-only libs
include(FetchContent)

# nlohmann/json
FetchContent_Declare(
    nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.11.3
)
FetchContent_MakeAvailable(nlohmann_json)

# asio (standalone, header-only)
FetchContent_Declare(
    asio
    GIT_REPOSITORY https://github.com/chriskohlhoff/asio.git
    GIT_TAG asio-1-30-2
)
FetchContent_MakeAvailable(asio)

# websocketpp
FetchContent_Declare(
    websocketpp
    GIT_REPOSITORY https://github.com/zaphoyd/websocketpp.git
    GIT_TAG 0.8.2
)
FetchContent_MakeAvailable(websocketpp)

# spdlog
FetchContent_Declare(
    spdlog
    GIT_REPOSITORY https://github.com/gabime/spdlog.git
    GIT_TAG v1.13.0
)
FetchContent_MakeAvailable(spdlog)

# ── Sources ───────────────────────────────────────────────────
set(BACKEND_SOURCES
    src/main.cpp
    src/core/thread_pool.cpp
    src/core/data_queue.cpp
    src/core/pipeline.cpp
    src/protocol/protocol_def.cpp
    src/protocol/decoder.cpp
    src/protocol/encoder.cpp
    src/network/udp_receiver.cpp
    src/network/ws_server.cpp
    src/network/http_server.cpp
)

add_executable(ctsim_backend ${BACKEND_SOURCES})

target_include_directories(ctsim_backend PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/backend/include
    ${CMAKE_CURRENT_SOURCE_DIR}/backend/src
    ${nlohmann_json_SOURCE_DIR}/single_include
    ${asio_SOURCE_DIR}/asio/include
    ${websocketpp_SOURCE_DIR}
    ${spdlog_SOURCE_DIR}/include
)

target_compile_definitions(ctsim_backend PRIVATE
    ASIO_STANDALONE
)

# ── Platform link ─────────────────────────────────────────────
if(WIN32)
    target_link_libraries(ctsim_backend PRIVATE ws2_32)
endif()

# ── Install ───────────────────────────────────────────────────
install(TARGETS ctsim_backend RUNTIME DESTINATION bin)
install(DIRECTORY frontend/ DESTINATION share/ctsim/frontend)

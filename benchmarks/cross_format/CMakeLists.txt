# ------------------------------------------------------------------
# CROSS-FORMAT BENCHMARK — MessageFrame vs protobuf vs nlohmann/json
# vs msgpack-cxx on the same telemetry scenario.
#
# Optional: requires a system protobuf and network access on the first
# configure (nlohmann/json is fetched as a single header). Enable with:
#   cmake -B build -DMSGFRAME_BUILD_CROSS_BENCHMARK=ON
# Full results and methodology: docs/performance.md
# ------------------------------------------------------------------
find_package(Protobuf REQUIRED)
protobuf_generate_cpp(PROTO_SRCS PROTO_HDRS telemetry.proto)

include(FetchContent)
FetchContent_Declare(nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json
    GIT_TAG v3.11.3
)
FetchContent_MakeAvailable(nlohmann_json)

add_executable(mf_crossbench
    main.cpp
    bench.h
    backend_mf.cpp
    backend_pb.cpp
    backend_json.cpp
    backend_msgpack.cpp
    ${PROTO_SRCS}
)

target_link_libraries(mf_crossbench PRIVATE msg_frame protobuf nlohmann_json::nlohmann_json)
target_include_directories(mf_crossbench PRIVATE
    ${CMAKE_CURRENT_BINARY_DIR}
    ${MSGPACK_INCLUDE_DIR}
)

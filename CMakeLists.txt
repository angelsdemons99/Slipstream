cmake_minimum_required(VERSION 3.20)

project(Slipstream LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(SLIPSTREAM_COMMON_SOURCES
  src/protocol.cpp
  src/frame_parser.cpp
  src/tcp_frame_session.cpp
  src/socket.cpp
)

set(SLIPSTREAM_ENGINE_SOURCES
  src/fixed_point.cpp
  src/l1_book.cpp
  src/rolling_vwap.cpp
  src/latency_tracker.cpp
  src/slipstream_engine.cpp
  src/server_control.cpp
)

add_executable(slipstream
  src/slipstream_main.cpp
  src/md_session.cpp
  src/oe_session.cpp
  ${SLIPSTREAM_ENGINE_SOURCES}
  ${SLIPSTREAM_COMMON_SOURCES}
)

add_executable(slipstream_tests
  src/test_main.cpp
  src/md_session.cpp
  src/oe_session.cpp
  src/md_replay.cpp
  src/oe_replay.cpp
  src/csv_reader.cpp
  ${SLIPSTREAM_ENGINE_SOURCES}
  ${SLIPSTREAM_COMMON_SOURCES}
)

add_executable(md_client
  src/md_client.cpp
  src/md_replay.cpp
  src/csv_reader.cpp
  src/protocol.cpp
  src/frame_parser.cpp
  src/tcp_frame_session.cpp
  src/socket.cpp
)

add_executable(oe_client
  src/oe_client.cpp
  src/oe_replay.cpp
  src/csv_reader.cpp
  src/protocol.cpp
  src/frame_parser.cpp
  src/tcp_frame_session.cpp
  src/socket.cpp
)

foreach(target slipstream slipstream_tests md_client oe_client)
  target_include_directories(${target} PRIVATE include)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /permissive-)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
  endif()
endforeach()

if(WIN32)
  foreach(target slipstream slipstream_tests md_client oe_client)
    target_link_libraries(${target} PRIVATE ws2_32)
  endforeach()
endif()

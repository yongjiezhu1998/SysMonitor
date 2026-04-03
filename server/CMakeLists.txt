cmake_minimum_required(VERSION 3.20)

find_package(nlohmann_json 3.2.0 REQUIRED)

add_executable(sysmon-server
  src/main.cpp
  src/FrameCodec.cpp
  src/ClientSession.cpp
  src/MetricsCollector.cpp
  src/ProcessCollector.cpp
  src/LogTailer.cpp
  src/ShellRunner.cpp
)

target_include_directories(sysmon-server PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/../common
  ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(sysmon-server PRIVATE nlohmann_json::nlohmann_json)

if(UNIX AND NOT APPLE)
  target_compile_definitions(sysmon-server PRIVATE SYSMON_LINUX=1)
endif()

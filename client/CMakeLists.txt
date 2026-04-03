cmake_minimum_required(VERSION 3.20)

find_package(Qt6 REQUIRED COMPONENTS Core Widgets Network)

set(CMAKE_AUTOMOC ON)

set(CLIENT_SOURCES
  src/main.cpp
  src/MainWindow.cpp
  src/SysMonConnection.cpp
  src/TrendWidget.cpp
)

set(CLIENT_HEADERS
  include/MainWindow.hpp
  include/SysMonConnection.hpp
  include/TrendWidget.hpp
)

qt_add_executable(sysmon-client ${CLIENT_SOURCES} ${CLIENT_HEADERS})

target_include_directories(sysmon-client PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/../common
  ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(sysmon-client PRIVATE
  Qt6::Core
  Qt6::Widgets
  Qt6::Network
)

set_target_properties(sysmon-client PROPERTIES
  WIN32_EXECUTABLE ON
  MACOSX_BUNDLE ON
)

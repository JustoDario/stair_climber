cmake_minimum_required(VERSION 3.8)
project(stair_climber_macro)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(geometry_msgs REQUIRED)
find_package(lsrc_interfaces REQUIRED)
find_package(rclcpp REQUIRED)
find_package(rclcpp_action REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(std_msgs REQUIRED)
find_package(yaml-cpp REQUIRED)

# Macro file (segments): reading and writing, shared by the recorder and the player.
add_library(macro_file src/macro_file.cpp)
target_compile_features(macro_file PUBLIC cxx_std_17)
target_include_directories(macro_file PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include> $<INSTALL_INTERFACE:include>)
target_link_libraries(macro_file yaml-cpp)

set(NODE_LIBS macro_file rclcpp::rclcpp rclcpp_action::rclcpp_action
  ${geometry_msgs_TARGETS} ${lsrc_interfaces_TARGETS} ${sensor_msgs_TARGETS} ${std_msgs_TARGETS})

# Keyboard teleoperation that records the expert's commands (run it in a terminal: calleja grabar).
add_executable(macro_teleop src/macro_teleop.cpp)
target_link_libraries(macro_teleop ${NODE_LIBS})

# Plays a recorded macro segment by segment (calleja play).
add_executable(macro_player src/macro_player.cpp)
target_link_libraries(macro_player ${NODE_LIBS})

install(TARGETS macro_file macro_teleop macro_player
  ARCHIVE DESTINATION lib LIBRARY DESTINATION lib RUNTIME DESTINATION lib/${PROJECT_NAME})
install(DIRECTORY macros DESTINATION share/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_cmake_gtest REQUIRED)
  ament_add_gtest(test_macro_file test/test_macro_file.cpp)
  target_link_libraries(test_macro_file macro_file)
endif()

ament_package()

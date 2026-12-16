cmake_minimum_required(VERSION 3.8)
project(stair_climber_manager)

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

# Simple orchestrator for a fixed scenario: obstacle in front, then the stairs.
add_executable(stairclimber_simple src/stairclimber_simple.cpp)
target_compile_features(stairclimber_simple PUBLIC cxx_std_17)
target_link_libraries(stairclimber_simple rclcpp::rclcpp rclcpp_action::rclcpp_action
  ${geometry_msgs_TARGETS} ${lsrc_interfaces_TARGETS} ${sensor_msgs_TARGETS} ${std_msgs_TARGETS})

# Alternative with the camera angles of stair_climber_vision (std_msgs/Float64 topics, no build dependency).
add_executable(stairclimber_vision src/stairclimber_vision.cpp)
target_compile_features(stairclimber_vision PUBLIC cxx_std_17)
target_link_libraries(stairclimber_vision rclcpp::rclcpp rclcpp_action::rclcpp_action
  ${geometry_msgs_TARGETS} ${lsrc_interfaces_TARGETS} ${sensor_msgs_TARGETS} ${std_msgs_TARGETS})

install(TARGETS stairclimber_simple stairclimber_vision RUNTIME DESTINATION lib/${PROJECT_NAME})
install(DIRECTORY config launch DESTINATION share/${PROJECT_NAME})

ament_package()

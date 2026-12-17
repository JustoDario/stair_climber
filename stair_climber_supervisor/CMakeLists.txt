cmake_minimum_required(VERSION 3.8)
project(stair_climber_supervisor)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(diagnostic_msgs REQUIRED)
find_package(rcl_interfaces REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(std_msgs REQUIRED)

# General state of the robot: sensors, servos, network, Pi and ROS -> /diagnostics and /robot_status.
add_executable(robot_supervisor src/robot_supervisor_node.cpp)
target_compile_features(robot_supervisor PUBLIC cxx_std_17)
target_include_directories(robot_supervisor PRIVATE include)
target_link_libraries(robot_supervisor rclcpp::rclcpp
  ${diagnostic_msgs_TARGETS} ${rcl_interfaces_TARGETS} ${sensor_msgs_TARGETS} ${std_msgs_TARGETS})

install(TARGETS robot_supervisor DESTINATION lib/${PROJECT_NAME})
install(DIRECTORY config launch DESTINATION share/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_cmake_gtest REQUIRED)
  ament_add_gtest(test_checks test/test_checks.cpp)
  target_include_directories(test_checks PRIVATE include)
endif()

ament_package()

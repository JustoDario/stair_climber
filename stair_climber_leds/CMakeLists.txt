cmake_minimum_required(VERSION 3.8)
project(stair_climber_leds)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(diagnostic_msgs REQUIRED)
find_package(std_msgs REQUIRED)
find_package(geometry_msgs REQUIRED)
find_package(PkgConfig REQUIRED)
# libgpiod v1 API (1.6 in Ubuntu 24.04). The v2 API is different.
pkg_check_modules(GPIOD REQUIRED IMPORTED_TARGET "libgpiod>=1.4" "libgpiod<2")

# Status LEDs (green GPIO27, red GPIO22, blue GPIO5): state and faults of the robot.
add_executable(status_leds src/status_leds_node.cpp src/led_output.cpp)
target_compile_features(status_leds PUBLIC cxx_std_17)
target_include_directories(status_leds PRIVATE include)
target_link_libraries(status_leds PkgConfig::GPIOD rclcpp::rclcpp
  ${diagnostic_msgs_TARGETS} ${std_msgs_TARGETS} ${geometry_msgs_TARGETS})

install(TARGETS status_leds DESTINATION lib/${PROJECT_NAME})
install(DIRECTORY config launch DESTINATION share/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_cmake_gtest REQUIRED)
  ament_add_gtest(test_status_leds_logic test/test_status_leds_logic.cpp)
  target_include_directories(test_status_leds_logic PRIVATE include)
endif()

ament_package()

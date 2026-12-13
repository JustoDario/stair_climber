cmake_minimum_required(VERSION 3.8)
project(stair_climber_sensors)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(PkgConfig REQUIRED)
# libgpiod v1 API (1.6 in Ubuntu 24.04 and Raspberry Pi OS Bookworm). The v2 API is different.
pkg_check_modules(GPIOD REQUIRED IMPORTED_TARGET "libgpiod>=1.4" "libgpiod<2")

# GPIO driver (HC-SR04 and LED outputs), shared by the nodes and the bench probe.
add_library(sensors_gpio STATIC src/gpio.cpp)
target_compile_features(sensors_gpio PUBLIC cxx_std_17)
target_include_directories(sensors_gpio PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
target_link_libraries(sensors_gpio PUBLIC PkgConfig::GPIOD)

# Measures and publishes /front_distance.
add_executable(hc_sr04_node src/hc_sr04_node.cpp)
target_link_libraries(hc_sr04_node sensors_gpio rclcpp::rclcpp ${sensor_msgs_TARGETS})

# Reads /front_distance: log, LEDs and timeout (example for the orchestrator).
add_executable(front_distance_monitor src/front_distance_monitor.cpp)
target_link_libraries(front_distance_monitor sensors_gpio rclcpp::rclcpp ${sensor_msgs_TARGETS})

# Bench check of the wiring without ROS.
add_executable(hc_sr04_probe src/hc_sr04_probe.cpp)
target_link_libraries(hc_sr04_probe sensors_gpio)

install(TARGETS hc_sr04_node front_distance_monitor hc_sr04_probe DESTINATION lib/${PROJECT_NAME})
install(PROGRAMS scripts/range_stats.py DESTINATION lib/${PROJECT_NAME})
install(DIRECTORY config launch DESTINATION share/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_cmake_gtest REQUIRED)
  ament_add_gtest(test_hc_sr04_math test/test_hc_sr04_math.cpp)
  target_include_directories(test_hc_sr04_math PRIVATE include)
endif()

ament_package()

cmake_minimum_required(VERSION 3.8)
project(stair_climber_bringup)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(std_msgs REQUIRED)
find_package(yaml-cpp REQUIRED)
find_package(Qt5 REQUIRED COMPONENTS Widgets)
find_package(sensor_msgs REQUIRED)
find_package(pluginlib REQUIRED)
find_package(lsrc_mov_control REQUIRED)

# Servo calibration GUI of the real robot (servo_calibration.launch.py)
add_executable(servo_calibration src/servo_calibration.cpp)
target_compile_features(servo_calibration PUBLIC cxx_std_17)
target_link_libraries(servo_calibration Qt5::Widgets yaml-cpp)
ament_target_dependencies(servo_calibration rclcpp std_msgs)
install(TARGETS servo_calibration DESTINATION lib/${PROJECT_NAME})

# Servo post-calibration (servo_post_calibration.launch.py): GUI (laptop), watchdog (robot) and fake robot (tests)
add_executable(servo_post_calibration src/servo_post_calibration.cpp)
target_compile_features(servo_post_calibration PUBLIC cxx_std_17)
target_include_directories(servo_post_calibration PRIVATE include)
target_link_libraries(servo_post_calibration Qt5::Widgets yaml-cpp lsrc_mov_control::lsrc_mov_control)
ament_target_dependencies(servo_post_calibration rclcpp std_msgs sensor_msgs pluginlib)

add_executable(pulse_watchdog src/pulse_watchdog.cpp)
target_compile_features(pulse_watchdog PUBLIC cxx_std_17)
target_include_directories(pulse_watchdog PRIVATE include)
target_link_libraries(pulse_watchdog yaml-cpp)
ament_target_dependencies(pulse_watchdog rclcpp std_msgs)

add_executable(fake_servo_robot src/fake_servo_robot.cpp)
target_compile_features(fake_servo_robot PUBLIC cxx_std_17)
target_link_libraries(fake_servo_robot yaml-cpp)
ament_target_dependencies(fake_servo_robot rclcpp std_msgs sensor_msgs)

install(TARGETS servo_post_calibration pulse_watchdog fake_servo_robot DESTINATION lib/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_cmake_gtest REQUIRED)
  ament_add_gtest(servo_range_test test/servo_range_test.cpp)
  target_include_directories(servo_range_test PRIVATE include)
  target_link_libraries(servo_range_test yaml-cpp)
endif()

install(DIRECTORY
  calibration
  config
  launch
  rviz
  worlds
  DESTINATION share/${PROJECT_NAME}
)

ament_package()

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

# Servo calibration GUI of the real robot (servo_calibration.launch.py)
add_executable(servo_calibration src/servo_calibration.cpp)
target_compile_features(servo_calibration PUBLIC cxx_std_17)
target_link_libraries(servo_calibration Qt5::Widgets yaml-cpp)
ament_target_dependencies(servo_calibration rclcpp std_msgs)
install(TARGETS servo_calibration DESTINATION lib/${PROJECT_NAME})

install(DIRECTORY
  calibration
  config
  launch
  rviz
  worlds
  DESTINATION share/${PROJECT_NAME}
)

ament_package()

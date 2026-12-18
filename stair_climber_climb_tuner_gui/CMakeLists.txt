cmake_minimum_required(VERSION 3.8)
project(stair_climber_climb_tuner_gui)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(lsrc_mov_control REQUIRED)
find_package(pluginlib REQUIRED)
find_package(rclcpp REQUIRED)
find_package(rcl_interfaces REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(stair_climber_locomotion REQUIRED)
find_package(std_msgs REQUIRED)
find_package(std_srvs REQUIRED)
find_package(urdf REQUIRED)
find_package(Qt5 REQUIRED COMPONENTS Widgets)

add_executable(climb_tuner_gui src/climb_tuner_gui.cpp)
target_compile_features(climb_tuner_gui PUBLIC cxx_std_17)
target_link_libraries(climb_tuner_gui Qt5::Widgets stair_climber_locomotion::climb_recipe
  lsrc_mov_control::lsrc_mov_control pluginlib::pluginlib rclcpp::rclcpp urdf::urdf ${rcl_interfaces_TARGETS}
  ${sensor_msgs_TARGETS} ${std_msgs_TARGETS} ${std_srvs_TARGETS})

install(TARGETS climb_tuner_gui DESTINATION lib/${PROJECT_NAME})
install(DIRECTORY launch rviz DESTINATION share/${PROJECT_NAME})

ament_package()

cmake_minimum_required(VERSION 3.8)
project(stair_climber_sim_sensors)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(sensor_msgs REQUIRED)

# HC-SR04 in simulation: Gazebo ray grid (PointCloud2) -> sensor_msgs/Range on /front_distance.
add_executable(hc_sr04_sim src/hc_sr04_sim.cpp)
target_compile_features(hc_sr04_sim PUBLIC cxx_std_17)
target_link_libraries(hc_sr04_sim rclcpp::rclcpp ${sensor_msgs_TARGETS})

install(TARGETS hc_sr04_sim RUNTIME DESTINATION lib/${PROJECT_NAME})
install(DIRECTORY config launch DESTINATION share/${PROJECT_NAME})

ament_package()

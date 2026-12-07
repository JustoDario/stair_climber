cmake_minimum_required(VERSION 3.8)
project(stair_climber_locomotion)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(lsrc_mov_control REQUIRED)
find_package(pluginlib REQUIRED)
find_package(rclcpp REQUIRED)

# The leg IK of the robot, loaded by the kinematic translator as a plugin.
add_library(stair_climber_leg_ik SHARED src/stair_climber_leg_ik.cpp)
target_compile_features(stair_climber_leg_ik PUBLIC cxx_std_17)
target_link_libraries(stair_climber_leg_ik lsrc_mov_control::lsrc_mov_control)
pluginlib_export_plugin_description_file(lsrc_mov_control stair_climber_leg_ik.xml)

install(TARGETS stair_climber_leg_ik ARCHIVE DESTINATION lib LIBRARY DESTINATION lib RUNTIME DESTINATION bin)
install(DIRECTORY config launch DESTINATION share/${PROJECT_NAME})

ament_package()

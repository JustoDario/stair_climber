cmake_minimum_required(VERSION 3.8)
project(stair_climber_locomotion)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(lsrc_mov_control REQUIRED)
find_package(lsrc_interfaces REQUIRED)
find_package(pluginlib REQUIRED)
find_package(rclcpp REQUIRED)
find_package(std_msgs REQUIRED)
find_package(std_srvs REQUIRED)
find_package(urdf REQUIRED)

# The leg IK of the robot, loaded by the kinematic translator as a plugin.
add_library(stair_climber_leg_ik SHARED src/stair_climber_leg_ik.cpp)
target_compile_features(stair_climber_leg_ik PUBLIC cxx_std_17)
target_link_libraries(stair_climber_leg_ik lsrc_mov_control::lsrc_mov_control)
pluginlib_export_plugin_description_file(lsrc_mov_control stair_climber_leg_ik.xml)

install(TARGETS stair_climber_leg_ik ARCHIVE DESTINATION lib LIBRARY DESTINATION lib RUNTIME DESTINATION bin)

# Stair climb split into phases (the recipe of climb_178), used by the climb tuner and by its GUI
# (stair_climber_climb_tuner_gui, on the laptop): exported as stair_climber_locomotion::climb_recipe.
add_library(climb_recipe STATIC src/climb_recipe.cpp)
target_compile_features(climb_recipe PUBLIC cxx_std_17)
target_include_directories(climb_recipe PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include/${PROJECT_NAME}>)
set_target_properties(climb_recipe PROPERTIES POSITION_INDEPENDENT_CODE ON)
install(TARGETS climb_recipe EXPORT export_climb_recipe ARCHIVE DESTINATION lib)
install(DIRECTORY include/ DESTINATION include/${PROJECT_NAME})
ament_export_targets(export_climb_recipe)

# Calibrator of the climb on the real robot: plays the climb phase by phase (replaces the FTG, like gait_tuner).
add_executable(climb_tuner src/climb_tuner.cpp)
target_link_libraries(climb_tuner climb_recipe lsrc_mov_control::lsrc_mov_control rclcpp::rclcpp pluginlib::pluginlib
  urdf::urdf ${lsrc_interfaces_TARGETS} ${std_msgs_TARGETS} ${std_srvs_TARGETS})
install(TARGETS climb_tuner DESTINATION lib/${PROJECT_NAME})

install(DIRECTORY config launch DESTINATION share/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_cmake_gtest REQUIRED)
  find_package(yaml-cpp REQUIRED)
  ament_add_gtest(test_climb_recipe test/test_climb_recipe.cpp)
  target_link_libraries(test_climb_recipe climb_recipe yaml-cpp::yaml-cpp)
  target_compile_definitions(test_climb_recipe PRIVATE
    EMOTES_FILE="${CMAKE_CURRENT_SOURCE_DIR}/config/stair_climber_emotes.yaml")
endif()

ament_package()

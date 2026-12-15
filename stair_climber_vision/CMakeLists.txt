cmake_minimum_required(VERSION 3.8)
project(stair_climber_vision)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(std_msgs REQUIRED)
find_package(cv_bridge REQUIRED)
find_package(tf2_ros REQUIRED)
find_package(OpenCV REQUIRED COMPONENTS core imgproc calib3d)

# Detection library: plain OpenCV, no ROS (tested on its own).
add_library(${PROJECT_NAME}_core SHARED
  src/camera_model.cpp
  src/stair_detector.cpp
  src/obstacle_detector.cpp
)
target_compile_features(${PROJECT_NAME}_core PUBLIC cxx_std_17)
target_include_directories(${PROJECT_NAME}_core PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include/${PROJECT_NAME}>)
target_link_libraries(${PROJECT_NAME}_core PUBLIC ${OpenCV_LIBS})
target_include_directories(${PROJECT_NAME}_core SYSTEM PUBLIC ${OpenCV_INCLUDE_DIRS})

add_executable(stair_vision_node src/vision_node.cpp)
target_link_libraries(stair_vision_node
  ${PROJECT_NAME}_core
  rclcpp::rclcpp
  cv_bridge::cv_bridge
  tf2_ros::tf2_ros
  ${sensor_msgs_TARGETS}
  ${std_msgs_TARGETS}
)

install(DIRECTORY include/ DESTINATION include/${PROJECT_NAME})
install(TARGETS ${PROJECT_NAME}_core EXPORT export_${PROJECT_NAME}
  ARCHIVE DESTINATION lib LIBRARY DESTINATION lib RUNTIME DESTINATION bin)
install(TARGETS stair_vision_node DESTINATION lib/${PROJECT_NAME})
install(DIRECTORY config launch DESTINATION share/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_cmake_gtest REQUIRED)
  ament_add_gtest(test_detectors test/test_detectors.cpp)
  target_link_libraries(test_detectors ${PROJECT_NAME}_core)
endif()

ament_export_targets(export_${PROJECT_NAME} HAS_LIBRARY_TARGET)
ament_export_dependencies(OpenCV)
ament_package()

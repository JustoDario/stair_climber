cmake_minimum_required(VERSION 3.8)
project(stair_climber_controllers)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
set(CONTROLLER_DEPS rclcpp rclcpp_action std_msgs std_srvs geometry_msgs sensor_msgs trajectory_msgs control_msgs
  lsrc_interfaces)
foreach(dep ${CONTROLLER_DEPS})
  find_package(${dep} REQUIRED)
endforeach()

# Which controllers to build (TORNEO.md):
#   seleccion (default)       the ones in seleccion.txt (what the Pi builds)
#   all                       every controller (CI)
#   <persona>                 every controller of that person, plus the selected ones
#   <persona>/<controller>    that one, plus the selected ones (several separated by ';')
set(CONTROLLERS "seleccion" CACHE STRING "seleccion | all | <persona> | <persona>/<controller>[;...]")
set(PEOPLE referencia erik justo juan rosi)

# controller_node(<name> <sources...>): executable <persona>_<controller>_<name>, sources relative to the controller
# folder. To be called from <persona>/<controller>/controller.cmake.
function(controller_node name)
  set(target ${CONTROLLER_PREFIX}_${name})
  set(sources ${ARGN})
  list(TRANSFORM sources PREPEND "${CONTROLLER_DIR}/")
  add_executable(${target} ${sources})
  target_compile_features(${target} PUBLIC cxx_std_17)
  ament_target_dependencies(${target} ${CONTROLLER_DEPS})
  install(TARGETS ${target} DESTINATION lib/${PROJECT_NAME})
endfunction()

# Controllers in seleccion.txt
set(selected "")
file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/seleccion.txt lines ENCODING UTF-8 REGEX "^[a-z]")
foreach(line ${lines})
  string(REGEX REPLACE "^[a-z_]+[ \t]+" "" ctrl "${line}")
  string(STRIP "${ctrl}" ctrl)
  if(NOT ctrl STREQUAL "ninguno")
    list(APPEND selected ${ctrl})
  endif()
endforeach()

# Every controller folder: <persona>/<controller>/controller.cmake
set(available "")
foreach(person ${PEOPLE})
  file(GLOB dirs LIST_DIRECTORIES true RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/${person}/*)
  foreach(d ${dirs})
    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${d}/controller.cmake)
      list(APPEND available ${d})
    endif()
  endforeach()
endforeach()

set(build "")
foreach(c ${available})
  string(REGEX REPLACE "/.*" "" person "${c}")
  if(CONTROLLERS STREQUAL "all" OR c IN_LIST selected OR c IN_LIST CONTROLLERS OR person IN_LIST CONTROLLERS)
    list(APPEND build ${c})
  endif()
endforeach()
foreach(c ${selected})
  if(NOT c IN_LIST available)
    message(FATAL_ERROR "seleccion.txt: '${c}' no existe (falta ${c}/controller.cmake)")
  endif()
endforeach()
message(STATUS "Controllers (CONTROLLERS=${CONTROLLERS}): ${build}")

foreach(c ${build})
  set(CONTROLLER_DIR ${CMAKE_CURRENT_SOURCE_DIR}/${c})
  string(REPLACE "/" "_" CONTROLLER_PREFIX "${c}")
  include(${CONTROLLER_DIR}/controller.cmake)
  foreach(sub launch config)
    if(EXISTS ${CONTROLLER_DIR}/${sub})
      install(DIRECTORY ${c}/${sub} DESTINATION share/${PROJECT_NAME}/${c})
    endif()
  endforeach()
endforeach()

install(DIRECTORY launch torneo DESTINATION share/${PROJECT_NAME})
install(FILES seleccion.txt DESTINATION share/${PROJECT_NAME})
install(PROGRAMS torneo/evaluar.py DESTINATION lib/${PROJECT_NAME})

ament_package()

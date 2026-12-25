cmake_minimum_required(VERSION 3.16)

get_filename_component(DP8382X_SOURCE_DIR "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
set(EXTRA_COMPONENT_DIRS "${DP8382X_SOURCE_DIR}")
file(READ "${DP8382X_SOURCE_DIR}/library.json" DP8382X_MANIFEST)
string(JSON PROJECT_VER GET "${DP8382X_MANIFEST}" version)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
if(NOT IDF_TARGET MATCHES "^(esp32p4|esp32s31)$")
  message(FATAL_ERROR "The native adapter link fixture requires ESP32-P4 or ESP32-S31")
endif()
# The component manager records the target. Keep concurrent builds independent.
idf_build_set_property(DEPENDENCIES_LOCK "${CMAKE_BINARY_DIR}/dependencies.lock")
project(dp8382x_adapter_link)

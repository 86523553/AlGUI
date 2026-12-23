cmake_minimum_required(VERSION 3.20)
project(AlGUIMobileDemo LANGUAGES C CXX)

if(NOT ANDROID)
  message(FATAL_ERROR "Configure with the Android NDK CMake toolchain")
endif()

set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(ALGUI_BUILD_SHARED OFF)
set(ALGUI_BUILD_DEMO OFF)
set(ALGUI_DESKTOP_SERVICES OFF)
add_subdirectory(../../.. algui)

add_library(algui_demo SHARED android_host.cpp ../scene.cpp)
include(../scene.cmake)
algui_mobile_content(algui_demo)
target_compile_features(algui_demo PRIVATE cxx_std_20)
target_link_libraries(algui_demo PRIVATE AlGUI::algui jnigraphics)
target_link_options(algui_demo PRIVATE "-Wl,-z,max-page-size=16384")
if(ANDROID_ABI STREQUAL "arm64-v8a")
  # Older ARM translation layers on Android 9 cannot load packed RELR entries.
  target_link_options(algui_demo PRIVATE "-Wl,--pack-dyn-relocs=none")
endif()
set_target_properties(algui_demo PROPERTIES CXX_VISIBILITY_PRESET hidden)

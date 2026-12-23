cmake_minimum_required(VERSION 3.25)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "iOS" OR NOT CMAKE_GENERATOR STREQUAL "Xcode")
  message(FATAL_ERROR "Use Xcode with -DCMAKE_SYSTEM_NAME=iOS and an iPhone device or simulator SDK")
endif()

set(CMAKE_OSX_ARCHITECTURES arm64 CACHE STRING "Target Apple Silicon or a physical iPhone/iPad")
set(CMAKE_OSX_DEPLOYMENT_TARGET 16.0 CACHE STRING "Minimum iOS version")
project(AlGUIExample LANGUAGES C CXX OBJCXX)

set(ALGUI_BUILD_SHARED OFF)
add_subdirectory(../../.. algui)
add_executable(AlGUIExample MACOSX_BUNDLE main.mm ../scene.cpp)
include(../scene.cmake)
algui_mobile_content(AlGUIExample)
target_compile_features(AlGUIExample PRIVATE cxx_std_20)

# Keep the relative license links in NOTICES.md usable inside the app bundle.
set(root "${CMAKE_CURRENT_SOURCE_DIR}/../../..")
set(notices "${root}/third_party/NOTICES.md")
file(READ "${notices}" index)
string(REGEX MATCHALL "\\([a-zA-Z0-9_-]+/[a-zA-Z0-9_./-]+\\)" links "${index}")
set(licenses "LICENSE" "third_party/NOTICES.md")
foreach(link IN LISTS links)
  string(REGEX REPLACE "^\\((.*)\\)$" "third_party/\\1" path "${link}")
  list(APPEND licenses "${path}")
endforeach()
list(REMOVE_DUPLICATES licenses)
foreach(file IN LISTS licenses)
  get_filename_component(folder "${file}" DIRECTORY)
  target_sources(AlGUIExample PRIVATE "${root}/${file}")
  set_source_files_properties("${root}/${file}" PROPERTIES
    MACOSX_PACKAGE_LOCATION "Resources/licenses/${folder}")
endforeach()
target_link_libraries(AlGUIExample PRIVATE AlGUI::algui
    "-framework Foundation" "-framework UIKit" "-framework QuartzCore" "-framework CoreGraphics")
set_target_properties(AlGUIExample PROPERTIES
    OBJCXX_STANDARD 20
    OBJCXX_STANDARD_REQUIRED YES
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist"
    XCODE_ATTRIBUTE_CLANG_ENABLE_OBJC_ARC YES
    XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "org.alongscode.algui.sample"
    XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY "1,2"
    XCODE_GENERATE_SCHEME YES)

if(ALGUI_MOBILE_MOTION)
  set_target_properties(AlGUIExample PROPERTIES
    XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "org.alongscode.algui.motion")
endif()

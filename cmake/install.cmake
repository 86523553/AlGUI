include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
set(algui_config_dir "${CMAKE_INSTALL_LIBDIR}/cmake/AlGUI")
set(algui_share "${CMAKE_INSTALL_DATADIR}/AlGUI")
set(algui_install_targets algui)
if(NOT ALGUI_BUILD_SHARED)
  list(APPEND algui_install_targets algui_svg)
  if(ALGUI_BUILD_DECL)
    list(APPEND algui_install_targets algui_lexbor algui_yyjson)
  endif()
  if(ALGUI_SKIA_ARCHIVES)
    install(FILES ${ALGUI_SKIA_ARCHIVES} DESTINATION "${CMAKE_INSTALL_LIBDIR}/algui")
  endif()
endif()
install(TARGETS ${algui_install_targets} EXPORT AlGUITargets
  ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
  LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
  RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
  INCLUDES DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
install(DIRECTORY include/algui DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
        FILES_MATCHING PATTERN "*.h" PATTERN "*.hpp")
if(WIN32 AND ALGUI_BACKEND STREQUAL "skia")
  install(FILES "${icu_data}" DESTINATION "${CMAKE_INSTALL_BINDIR}")
endif()
install(FILES LICENSE DESTINATION "${algui_share}" COMPONENT Licenses)
# Keep relative links in the notice index valid in both the source tree and the SDK.
set(algui_notices "${algui_share}/licenses")
install(FILES third_party/NOTICES.md DESTINATION "${algui_notices}" COMPONENT Licenses)
foreach(dep plutosvg plutovg yyjson lexbor skia)
  install(FILES "third_party/${dep}/LICENSE" DESTINATION "${algui_notices}/${dep}" COMPONENT Licenses)
endforeach()
install(FILES third_party/plutovg/LICENSE-stb DESTINATION "${algui_notices}/plutovg" COMPONENT Licenses)
install(FILES third_party/plutovg/source/FTL.TXT DESTINATION "${algui_notices}/plutovg/source" COMPONENT Licenses)
install(FILES third_party/lexbor/LICENSE-njs DESTINATION "${algui_notices}/lexbor" COMPONENT Licenses)
install(FILES third_party/llvm/LICENSE.TXT DESTINATION "${algui_notices}/llvm" COMPONENT Licenses)
install(DIRECTORY third_party/skia/licenses DESTINATION "${algui_notices}/skia" COMPONENT Licenses)
install(FILES third_party/skia/include/third_party/vulkan/LICENSE
  DESTINATION "${algui_notices}/skia/include/third_party/vulkan" COMPONENT Licenses)
if(ALGUI_BACKEND STREQUAL "skia")
  install(FILES "${ALGUI_SKIA_LIB_DIR}/LICENSE_SKIA" DESTINATION "${algui_notices}/skia" COMPONENT Licenses OPTIONAL)
endif()
install(DIRECTORY examples/installed/ DESTINATION "${algui_share}/example")
install(FILES examples/basic_window.c DESTINATION "${algui_share}/example")
install(FILES docs/distribution.md DESTINATION "${algui_share}")
install(EXPORT AlGUITargets NAMESPACE AlGUI:: DESTINATION "${algui_config_dir}")
configure_package_config_file(cmake/AlGUIConfig.cmake.in "${CMAKE_CURRENT_BINARY_DIR}/AlGUIConfig.cmake"
  INSTALL_DESTINATION "${algui_config_dir}" PATH_VARS CMAKE_INSTALL_LIBDIR CMAKE_INSTALL_BINDIR)
write_basic_package_version_file("${CMAKE_CURRENT_BINARY_DIR}/AlGUIConfigVersion.cmake"
  COMPATIBILITY ExactVersion)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/AlGUIConfig.cmake"
              "${CMAKE_CURRENT_BINARY_DIR}/AlGUIConfigVersion.cmake" DESTINATION "${algui_config_dir}")

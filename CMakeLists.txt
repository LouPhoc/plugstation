cmake_minimum_required(VERSION 4.0)
project(PlugStation VERSION "0.0.2" LANGUAGES C CXX)
set(PROJECT_DISPLAY_NAME "PlugStation")
set(PROJECT_IDENTIFIER "com.github.louphoc.plugstation")

include(GNUInstallDirs)

find_package(PkgConfig)
find_package(SDL3 REQUIRED)
pkg_check_modules(curl "libcurl" IMPORTED_TARGET REQUIRED)
pkg_check_modules(jansson "jansson" IMPORTED_TARGET REQUIRED)
add_library(curl::curl ALIAS PkgConfig::curl)
add_library(jansson::jansson ALIAS PkgConfig::jansson)

###
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

if(NOT MSVC)
  add_compile_options(
    "$<$<COMPILE_LANGUAGE:CXX>:-nostdinc++>"
    "$<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>"
    "$<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>"
    "$<$<COMPILE_LANGUAGE:CXX>:-fno-threadsafe-statics>")
  add_link_options(
    "$<$<LINK_LANGUAGE:CXX>:-nostdlib++>")
endif()

###
find_package(Git REQUIRED)

add_custom_target(update_git_id
  COMMAND "${CMAKE_COMMAND}"
    "-DGIT_EXECUTABLE=${GIT_EXECUTABLE}"
    "-DSOURCE_DIR=${CMAKE_SOURCE_DIR}"
    "-DOUTPUT_FILE=${CMAKE_BINARY_DIR}/src/git_id.h"
    -P "${CMAKE_SOURCE_DIR}/WriteGitId.cmake"
  BYPRODUCTS "${CMAKE_BINARY_DIR}/src/git_id.h"
  VERBATIM)

###
add_library(imgui STATIC)
target_sources(imgui PRIVATE
  "3p/imgui/imgui.cpp"
  "3p/imgui/imgui_demo.cpp"
  "3p/imgui/imgui_draw.cpp"
  "3p/imgui/imgui_tables.cpp"
  "3p/imgui/imgui_widgets.cpp"
  "3p/imgui/backends/imgui_impl_sdl3.cpp"
  "3p/imgui/backends/imgui_impl_sdlrenderer3.cpp")
target_compile_definitions(imgui PUBLIC
  "IMGUI_DEFINE_MATH_OPERATORS")
target_compile_definitions(imgui PRIVATE
  "IMGUI_DISABLE_DEFAULT_FONT")
target_include_directories(imgui PUBLIC
  "3p/imgui"
  "3p/imgui/backends")
target_link_libraries(imgui PRIVATE
  SDL3::SDL3)

###
add_library(strpool STATIC)
target_sources(strpool PRIVATE "3p/mattiasgustavsson/strpool.h")
target_compile_definitions(strpool PRIVATE "STRPOOL_IMPLEMENTATION")
target_include_directories(strpool PUBLIC "3p/mattiasgustavsson")
set_source_files_properties("3p/mattiasgustavsson/strpool.h" PROPERTIES
  LANGUAGE C)

###
if(NOT MSVC)
  add_compile_options(
    "-Wall"
    "-Wextra")
endif()

configure_file("src/dgs_config.h.in"
  "src/dgs_config.h")

add_executable(PlugStation WIN32 MACOSX_BUNDLE)
add_dependencies(PlugStation update_git_id)
target_sources(PlugStation PRIVATE
  "src/dgs_application.cc"
  "src/dgs_gamepad.cc"
  "src/dgs_imguiwindow.cc"
  "src/dgs_intensity.cc"
  "src/dgs_pattern.cc"
  "src/dgs_prefs.cc"
  "src/dgs_resource.cc"
  "src/dgs_sex.cc"
  "src/dgs_uigadgets.cc"
  "src/dgs_utility.cc")
if(WIN32)
  target_sources(PlugStation PRIVATE "res/win32/PlugStation.rc")
endif()
target_include_directories(PlugStation PRIVATE
  "${CMAKE_BINARY_DIR}/src")
if (MSVC)
  target_compile_options(PlugStation PRIVATE
    "/FI${CMAKE_SOURCE_DIR}/src/_auto.h")
else()
  target_compile_options(PlugStation PRIVATE
    "-include" "${CMAKE_SOURCE_DIR}/src/_auto.h")
endif()
target_link_libraries(PlugStation PRIVATE
  imgui SDL3::SDL3 curl::curl jansson::jansson strpool)
if(LINUX)
  target_link_libraries(PlugStation PRIVATE m)
endif()
if(APPLE)
  target_sources(PlugStation PRIVATE "res/icon/PlugStation.icns")
  set_source_files_properties("res/icon/PlugStation.icns" PROPERTIES
    MACOSX_PACKAGE_LOCATION "Resources")
  set_target_properties(PlugStation PROPERTIES
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_SOURCE_DIR}/res/macos/Info.plist.in"
    MACOSX_BUNDLE_BUNDLE_NAME "${PROJECT_DISPLAY_NAME}"
    MACOSX_BUNDLE_GUI_IDENTIFIER "${PROJECT_IDENTIFIER}"
    MACOSX_BUNDLE_ICON_FILE PlugStation.icns)
endif()

if(WIN32 OR APPLE)
  install(TARGETS PlugStation
    RUNTIME DESTINATION "."
    BUNDLE DESTINATION ".")
else()
  install(TARGETS PlugStation
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
  install(FILES "res/icon/PlugStation.svg"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps")
  install(FILES "res/icon/PlugStation.png"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps")
  install(FILES
    "res/desktop/PlugStation.desktop"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
endif()

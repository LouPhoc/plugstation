cmake_minimum_required(VERSION 4.0)
project(PlugStation VERSION "0.0.1" LANGUAGES C CXX)
set(PROJECT_DISPLAY_NAME "PlugStation")

include(GNUInstallDirs)

find_package(PkgConfig)
find_package(SDL3 REQUIRED)
pkg_check_modules(curl "libcurl" IMPORTED_TARGET REQUIRED)
pkg_check_modules(jansson "jansson" IMPORTED_TARGET REQUIRED)
add_library(curl::curl ALIAS PkgConfig::curl)
add_library(jansson::jansson ALIAS PkgConfig::jansson)

###
add_compile_options(
  "-nostdinc++"
  "-fno-rtti"
  "-fno-exceptions"
  "-fno-threadsafe-statics")
add_link_options(
  "-nostdlib++")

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
target_include_directories(imgui PUBLIC
  "3p/imgui"
  "3p/imgui/backends")

###
add_library(strpool STATIC)
target_sources(strpool PRIVATE "3p/mattiasgustavsson/strpool.h")
target_compile_definitions(strpool PRIVATE "STRPOOL_IMPLEMENTATION")
target_include_directories(strpool PUBLIC "3p/mattiasgustavsson")
set_source_files_properties("3p/mattiasgustavsson/strpool.h" PROPERTIES
  LANGUAGE C)

###
add_compile_options(
  "-Wall"
  "-Wextra")

configure_file("src/dgs_config.h.in"
  "src/dgs_config.h")

add_executable(PlugStation)
target_sources(PlugStation PRIVATE
  "src/dgs_application.cc"
  "src/dgs_gamepad.cc"
  "src/dgs_imguiwindow.cc"
  "src/dgs_intensity.cc"
  "src/dgs_pattern.cc"
  "src/dgs_resource.cc"
  "src/dgs_sex.cc"
  "src/dgs_uigadgets.cc"
  "src/dgs_utility.cc")
target_include_directories(PlugStation PRIVATE
  "${CMAKE_BINARY_DIR}/src")
target_compile_options(PlugStation PRIVATE
  "-include" "${CMAKE_SOURCE_DIR}/src/_auto.h")
target_link_libraries(PlugStation PRIVATE
  imgui SDL3::SDL3 curl::curl jansson::jansson strpool)

install(TARGETS PlugStation
  DESTINATION "${CMAKE_INSTALL_BINDIR}")
install(FILES
  "res/icon/PlugStation.svg"
  "res/icon/PlugStation.png"
  DESTINATION "${CMAKE_INSTALL_DATADIR}/pixmaps")
install(FILES
  "res/desktop/PlugStation.desktop"
  DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")

cmake_minimum_required(VERSION 3.20)

project(VoidPlayerNative VERSION 0.1.0 LANGUAGES C)

include(GNUInstallDirs)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

find_package(PkgConfig REQUIRED)
pkg_check_modules(GTK4 REQUIRED IMPORTED_TARGET gtk4>=4.10)
pkg_check_modules(GSTREAMER REQUIRED IMPORTED_TARGET gstreamer-1.0>=1.20)

add_executable(void-player-native src/main.c ../native/void_engine_gstreamer.c)
target_include_directories(void-player-native PRIVATE ../native)
target_link_libraries(void-player-native PRIVATE PkgConfig::GTK4 PkgConfig::GSTREAMER)
target_compile_options(void-player-native PRIVATE -Wall -Wextra -Wpedantic)
target_compile_definitions(void-player-native PRIVATE
    VOID_PLAYER_STYLE_PATH="${CMAKE_INSTALL_FULL_DATADIR}/void-player-native/style.css"
)

configure_file(resources/style.css style.css COPYONLY)

install(TARGETS void-player-native
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
install(FILES resources/style.css
    DESTINATION ${CMAKE_INSTALL_DATADIR}/void-player-native
)

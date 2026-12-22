cmake_minimum_required(VERSION 3.20)

project(VoidPlayerNative VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

find_package(PkgConfig REQUIRED)
pkg_check_modules(GTK4 REQUIRED IMPORTED_TARGET gtk4>=4.10)

add_executable(void-player-native src/main.c)
target_link_libraries(void-player-native PRIVATE PkgConfig::GTK4)
target_compile_options(void-player-native PRIVATE -Wall -Wextra -Wpedantic)

configure_file(resources/style.css style.css COPYONLY)

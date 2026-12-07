cmake_minimum_required(VERSION 3.20)

project(VOIDEngine LANGUAGES C CXX)

include(FetchContent)

set(FETCHCONTENT_QUIET OFF)

FetchContent_Declare(
    miniaudio
    GIT_REPOSITORY https://github.com/mackron/miniaudio.git
    GIT_TAG 0.11.26
    GIT_SHALLOW TRUE
)

FetchContent_GetProperties(miniaudio)
if(NOT miniaudio_POPULATED)
    FetchContent_Populate(miniaudio)
endif()

add_library(void_engine SHARED
    native/void_engine.c
    native/void_queue.cpp
)

target_include_directories(void_engine PRIVATE
    "${miniaudio_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/native"
)

target_compile_features(void_engine PRIVATE c_std_11 cxx_std_17)
target_compile_definitions(void_engine PRIVATE VOID_ENGINE_BUILD)

set_target_properties(void_engine PROPERTIES
    OUTPUT_NAME "void_engine"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/native/$<CONFIG>"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/native/$<CONFIG>"
    ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/native/$<CONFIG>"
)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(Threads REQUIRED)
    target_link_libraries(void_engine PRIVATE
        Threads::Threads
        m
        ${CMAKE_DL_LIBS}
    )
endif()

if(MSVC)
    set_property(TARGET void_engine PROPERTY
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
    )
    target_compile_options(void_engine PRIVATE /W4)
else()
    target_compile_options(void_engine PRIVATE -Wall -Wextra -Wpedantic)
endif()

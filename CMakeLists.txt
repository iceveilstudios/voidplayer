cmake_minimum_required(VERSION 3.20)

project(VOIDEngine LANGUAGES C)

set(VOID_AUDIO_BACKEND "AUTO" CACHE STRING "Audio backend: AUTO, MINIAUDIO or GSTREAMER")
set_property(CACHE VOID_AUDIO_BACKEND PROPERTY STRINGS AUTO MINIAUDIO GSTREAMER)

if(VOID_AUDIO_BACKEND STREQUAL "AUTO")
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        set(VOID_AUDIO_BACKEND "GSTREAMER")
    else()
        set(VOID_AUDIO_BACKEND "MINIAUDIO")
    endif()
endif()

if(VOID_AUDIO_BACKEND STREQUAL "GSTREAMER")
    if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
        message(FATAL_ERROR "The GStreamer backend is currently supported only on Linux.")
    endif()

    find_package(PkgConfig REQUIRED)
    pkg_check_modules(GSTREAMER REQUIRED IMPORTED_TARGET gstreamer-1.0>=1.18)

    add_library(void_engine SHARED
        native/void_engine_gstreamer.c
    )
    target_link_libraries(void_engine PRIVATE PkgConfig::GSTREAMER)

elseif(VOID_AUDIO_BACKEND STREQUAL "MINIAUDIO")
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
    )

    target_include_directories(void_engine PRIVATE
        "\${miniaudio_SOURCE_DIR}"
    )

    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        find_package(Threads REQUIRED)
        target_link_libraries(void_engine PRIVATE
            Threads::Threads
            m
            \${CMAKE_DL_LIBS}
        )
    endif()

else()
    message(FATAL_ERROR "Unknown VOID_AUDIO_BACKEND: \${VOID_AUDIO_BACKEND}")
endif()

target_compile_features(void_engine PRIVATE c_std_11)
target_compile_definitions(void_engine PRIVATE VOID_ENGINE_BUILD)

set_target_properties(void_engine PROPERTIES
    OUTPUT_NAME "void_engine"
    RUNTIME_OUTPUT_DIRECTORY "\${CMAKE_BINARY_DIR}/native/$<CONFIG>"
    LIBRARY_OUTPUT_DIRECTORY "\${CMAKE_BINARY_DIR}/native/$<CONFIG>"
    ARCHIVE_OUTPUT_DIRECTORY "\${CMAKE_BINARY_DIR}/native/$<CONFIG>"
)

if(MSVC)
    set_property(TARGET void_engine PROPERTY
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
    )
    target_compile_options(void_engine PRIVATE /W4)
else()
    target_compile_options(void_engine PRIVATE -Wall -Wextra -Wpedantic)
endif()

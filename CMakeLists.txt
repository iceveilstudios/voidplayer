cmake_minimum_required(VERSION 3.20)

# Keep the MSVC targets on the dynamic UCRT.
# Keep all MSVC targets, including SDL3, on the matching dynamic CRT (/MD).
# CMP0091 must be enabled before project() initializes the C/C++ toolchains.
cmake_policy(SET CMP0091 NEW)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
set(CMAKE_POLICY_DEFAULT_CMP0091 NEW)

project(VOIDEngine LANGUAGES C CXX)

include(FetchContent)

# Keep URL extraction timestamps current and compatible with CMake 3.20.
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()

set(FETCHCONTENT_QUIET OFF)

# SDL3 provides the cross-platform desktop window, renderer and native dialogs.
# Build it statically so the Lua desktop runtime does not need SDL3.dll/libSDL3.so.
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    SDL3
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG release-3.4.22
    GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(SDL3)

# Keep SDL3 on the same CRT as the VOID executable.
if(MSVC AND TARGET SDL3-static)
    set_property(TARGET SDL3-static PROPERTY
        MSVC_RUNTIME_LIBRARY "${CMAKE_MSVC_RUNTIME_LIBRARY}"
    )
endif()

FetchContent_Declare(
    miniaudio
    GIT_REPOSITORY https://github.com/mackron/miniaudio.git
    GIT_TAG 0.11.26
    GIT_SHALLOW TRUE
    # miniaudio is consumed as a single header, not as a CMake subproject.
    SOURCE_SUBDIR cmake-unused
)

FetchContent_MakeAvailable(miniaudio)

# Lua is embedded and linked statically into the native runtime.
FetchContent_Declare(
    lua
    URL https://www.lua.org/ftp/lua-5.4.9.tar.gz
    URL_HASH SHA256=2335b6c582a52654f94612bf10d2f4672805d05329aa6568b1d8cd9e5c6fb8e6
    # Lua is compiled from its C sources; it has no CMake project to add.
    SOURCE_SUBDIR cmake-unused
)

FetchContent_MakeAvailable(lua)

# FFmpeg is built from source by vcpkg with LGPL-only features and static libraries.
find_package(FFMPEG REQUIRED)

set(LUA_SOURCE_DIR "${lua_SOURCE_DIR}/src")

# Compile the Lua frontend into the executable instead of shipping loose scripts.
file(GLOB_RECURSE VOID_LUA_FILES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/lua/*.lua")
set(VOID_EMBEDDED_LUA_HEADER "${CMAKE_CURRENT_BINARY_DIR}/generated/void_embedded_lua.h")
add_custom_command(
    OUTPUT "${VOID_EMBEDDED_LUA_HEADER}"
    COMMAND "${CMAKE_COMMAND}"
        "-DLUA_ROOT=${CMAKE_CURRENT_SOURCE_DIR}/lua"
        "-DOUTPUT=${VOID_EMBEDDED_LUA_HEADER}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedLua.cmake"
    DEPENDS ${VOID_LUA_FILES} "${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedLua.cmake"
    COMMENT "Embedding the Lua frontend into VOID Player"
    VERBATIM
)


set(LUA_SOURCES
    ${LUA_SOURCE_DIR}/lapi.c
    ${LUA_SOURCE_DIR}/lauxlib.c
    ${LUA_SOURCE_DIR}/lbaselib.c
    ${LUA_SOURCE_DIR}/lcode.c
    ${LUA_SOURCE_DIR}/lcorolib.c
    ${LUA_SOURCE_DIR}/lctype.c
    ${LUA_SOURCE_DIR}/ldblib.c
    ${LUA_SOURCE_DIR}/ldebug.c
    ${LUA_SOURCE_DIR}/ldo.c
    ${LUA_SOURCE_DIR}/ldump.c
    ${LUA_SOURCE_DIR}/lfunc.c
    ${LUA_SOURCE_DIR}/lgc.c
    ${LUA_SOURCE_DIR}/linit.c
    ${LUA_SOURCE_DIR}/liolib.c
    ${LUA_SOURCE_DIR}/llex.c
    ${LUA_SOURCE_DIR}/lmathlib.c
    ${LUA_SOURCE_DIR}/lmem.c
    ${LUA_SOURCE_DIR}/loadlib.c
    ${LUA_SOURCE_DIR}/lobject.c
    ${LUA_SOURCE_DIR}/lopcodes.c
    ${LUA_SOURCE_DIR}/loslib.c
    ${LUA_SOURCE_DIR}/lparser.c
    ${LUA_SOURCE_DIR}/lstate.c
    ${LUA_SOURCE_DIR}/lstring.c
    ${LUA_SOURCE_DIR}/lstrlib.c
    ${LUA_SOURCE_DIR}/ltable.c
    ${LUA_SOURCE_DIR}/ltablib.c
    ${LUA_SOURCE_DIR}/ltm.c
    ${LUA_SOURCE_DIR}/lundump.c
    ${LUA_SOURCE_DIR}/lutf8lib.c
    ${LUA_SOURCE_DIR}/lvm.c
    ${LUA_SOURCE_DIR}/lzio.c
)

add_library(void_lua STATIC ${LUA_SOURCES})
target_include_directories(void_lua PUBLIC "${LUA_SOURCE_DIR}")
target_compile_features(void_lua PRIVATE c_std_99)

if(WIN32)
    # Lua detects Windows through _WIN32 in luaconf.h; defining LUA_USE_WINDOWS
    # here duplicates Lua's own definition and triggers MSVC C4005.
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_compile_definitions(void_lua PRIVATE LUA_USE_LINUX)
    target_link_libraries(void_lua PUBLIC m ${CMAKE_DL_LIBS})
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(Threads REQUIRED)
endif()

function(configure_void_engine target)
    target_include_directories(${target} PRIVATE
        "${miniaudio_SOURCE_DIR}"
        "${CMAKE_CURRENT_SOURCE_DIR}/native"
    )

    target_compile_features(${target} PRIVATE c_std_11 cxx_std_17)

    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        target_link_libraries(${target} PUBLIC Threads::Threads m ${CMAKE_DL_LIBS})
    endif()

    if(MSVC)
        target_compile_options(${target} PRIVATE /W4)
        set_property(TARGET ${target} PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL"
        )
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

set(VOID_ENGINE_SOURCES
    native/void_engine.c
    native/void_queue.cpp
)

# Keep the shared library until the old Python frontend is fully migrated.
add_library(void_engine SHARED EXCLUDE_FROM_ALL ${VOID_ENGINE_SOURCES})
target_compile_definitions(void_engine PRIVATE VOID_ENGINE_BUILD VOID_ENGINE_SHARED)
configure_void_engine(void_engine)

set_target_properties(void_engine PROPERTIES
    OUTPUT_NAME "void_engine"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/native/$<CONFIG>"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/native/$<CONFIG>"
    ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/native/$<CONFIG>"
)

# The new Lua executable uses a static copy of the native engine.
add_library(void_engine_static STATIC
    ${VOID_ENGINE_SOURCES}
    native/void_ffmpeg_decoder.cpp
)
set_target_properties(void_engine_static PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    OUTPUT_NAME "void_engine_static"
    ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/native/$<CONFIG>"
)
configure_void_engine(void_engine_static)
target_compile_definitions(void_engine_static PRIVATE VOID_ENGINE_WITH_FFMPEG)
target_include_directories(void_engine_static PRIVATE ${FFMPEG_INCLUDE_DIRS})
target_link_directories(void_engine_static PUBLIC ${FFMPEG_LIBRARY_DIRS})
target_link_libraries(void_engine_static PUBLIC ${FFMPEG_LIBRARIES})

add_library(void_lua_runtime STATIC native/void_lua.cpp)
target_include_directories(void_lua_runtime PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/native"
)
target_compile_features(void_lua_runtime PRIVATE cxx_std_17)
target_link_libraries(void_lua_runtime PUBLIC void_lua void_engine_static)

add_library(void_ui_runtime STATIC
    native/void_ui.cpp
    native/void_media.cpp
)
target_include_directories(void_ui_runtime PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/native"
    ${FFMPEG_INCLUDE_DIRS}
)
target_link_directories(void_ui_runtime PUBLIC ${FFMPEG_LIBRARY_DIRS})
target_compile_features(void_ui_runtime PRIVATE cxx_std_17)
target_link_libraries(void_ui_runtime PUBLIC
    void_lua
    SDL3::SDL3-static
    ${FFMPEG_LIBRARIES}
)

add_executable(void-player
    native/void_player_main.cpp
    native/void_performance.cpp
    native/void_performance_fallback.cpp
)
target_compile_features(void-player PRIVATE cxx_std_17)
target_compile_definitions(void-player PRIVATE VOID_PLAYER_VERSION="0.5.0")
target_include_directories(void-player PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_sources(void-player PRIVATE "${VOID_EMBEDDED_LUA_HEADER}")
target_link_libraries(void-player PRIVATE
    void_ui_runtime
    void_lua_runtime
)

set_target_properties(void-player PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<CONFIG>"
)

if(MSVC)
    foreach(target void_lua void_lua_runtime void_ui_runtime void-player)
        set_property(TARGET ${target} PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL"
        )
    endforeach()
    target_compile_options(void_lua_runtime PRIVATE /W4)
    target_compile_options(void_ui_runtime PRIVATE /W4)
    target_compile_options(void-player PRIVATE /W4)
    target_link_options(void-player PRIVATE "/INCREMENTAL:NO")
else()
    target_compile_options(void_lua_runtime PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(void_ui_runtime PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(void-player PRIVATE -Wall -Wextra -Wpedantic)
endif()

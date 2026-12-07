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

# Lua is embedded and linked statically into the native runtime.
FetchContent_Declare(
    lua
    URL https://www.lua.org/ftp/lua-5.4.9.tar.gz
    URL_HASH SHA256=2335b6c582a52654f94612bf10d2f4672805d05329aa6568b1d8cd9e5c6fb8e6
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

FetchContent_GetProperties(lua)
if(NOT lua_POPULATED)
    FetchContent_Populate(lua)
endif()

set(LUA_SOURCE_DIR "${lua_SOURCE_DIR}/src")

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
    target_compile_definitions(void_lua PRIVATE LUA_USE_WINDOWS)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_compile_definitions(void_lua PRIVATE LUA_USE_LINUX)
    target_link_libraries(void_lua PUBLIC m ${CMAKE_DL_LIBS})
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
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
        )
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(Threads REQUIRED)
endif()

set(VOID_ENGINE_SOURCES
    native/void_engine.c
    native/void_queue.cpp
)

# Shared build remains available during the Python-to-Lua migration.
add_library(void_engine SHARED ${VOID_ENGINE_SOURCES})
target_compile_definitions(void_engine PRIVATE VOID_ENGINE_BUILD VOID_ENGINE_SHARED)
configure_void_engine(void_engine)

set_target_properties(void_engine PROPERTIES
    OUTPUT_NAME "void_engine"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/native/$<CONFIG>"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/native/$<CONFIG>"
    ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/native/$<CONFIG>"
)

# The Lua executable links the engine statically; the shared target above
# is retained temporarily for the existing Python application.
add_library(void_engine_static STATIC ${VOID_ENGINE_SOURCES})
set_target_properties(void_engine_static PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    OUTPUT_NAME "void_engine_static"
    ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/native/$<CONFIG>"
)
configure_void_engine(void_engine_static)

add_library(void_lua_runtime STATIC
    native/void_lua.cpp
)
target_include_directories(void_lua_runtime PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/native"
)
target_compile_features(void_lua_runtime PRIVATE cxx_std_17)
target_link_libraries(void_lua_runtime PUBLIC
    void_lua
    void_engine_static
)

add_executable(void-player
    native/void_player_main.cpp
)
target_compile_features(void-player PRIVATE cxx_std_17)
target_compile_definitions(void-player PRIVATE VOID_PLAYER_VERSION="0.1.0")
target_link_libraries(void-player PRIVATE void_lua_runtime)

set_target_properties(void-player PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<CONFIG>"
)

if(MSVC)
    foreach(target void_lua void_lua_runtime void-player)
        set_property(TARGET ${target} PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
        )
    endforeach()
    target_compile_options(void_lua_runtime PRIVATE /W4)
    target_compile_options(void-player PRIVATE /W4)
else()
    target_compile_options(void_lua_runtime PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(void-player PRIVATE -Wall -Wextra -Wpedantic)
endif()

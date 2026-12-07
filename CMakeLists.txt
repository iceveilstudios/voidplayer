cmake_minimum_required(VERSION 3.20)

# Keep every MSVC target (including FetchContent dependencies) on the static CRT.
# CMP0091 must be enabled before project() initializes the C/C++ toolchains.
cmake_policy(SET CMP0091 NEW)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_POLICY_DEFAULT_CMP0091 NEW)

project(VOIDEngine LANGUAGES C CXX)

include(FetchContent)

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

# Do not rely on SDL's default CRT: it must match VOID's /MT executable.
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
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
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
add_library(void_engine SHARED ${VOID_ENGINE_SOURCES})
target_compile_definitions(void_engine PRIVATE VOID_ENGINE_BUILD VOID_ENGINE_SHARED)
configure_void_engine(void_engine)

set_target_properties(void_engine PROPERTIES
    OUTPUT_NAME "void_engine"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/native/$<CONFIG>"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/native/$<CONFIG>"
    ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/native/$<CONFIG>"
)

# The new Lua executable uses a static copy of the native engine.
add_library(void_engine_static STATIC ${VOID_ENGINE_SOURCES})
set_target_properties(void_engine_static PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    OUTPUT_NAME "void_engine_static"
    ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/native/$<CONFIG>"
)
configure_void_engine(void_engine_static)

add_library(void_lua_runtime STATIC native/void_lua.cpp)
target_include_directories(void_lua_runtime PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/native"
)
target_compile_features(void_lua_runtime PRIVATE cxx_std_17)
target_link_libraries(void_lua_runtime PUBLIC void_lua void_engine_static)

add_library(void_ui_runtime STATIC native/void_ui.cpp)
target_include_directories(void_ui_runtime PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/native"
)
target_compile_features(void_ui_runtime PRIVATE cxx_std_17)
target_link_libraries(void_ui_runtime PUBLIC void_lua SDL3::SDL3-static)

# Build the C# subsystem as an experimental NativeAOT static library.
# NativeAOT static libraries are less-supported than shared NativeAOT libraries.
find_program(DOTNET_EXECUTABLE dotnet REQUIRED)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "VOID Performance NativeAOT currently requires a 64-bit target.")
endif()

if(WIN32)
    set(VOID_PERFORMANCE_RID "win-x64")
    set(VOID_PERFORMANCE_LIBRARY_NAME "VoidPerformance.lib")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(VOID_PERFORMANCE_RID "linux-x64")
    set(VOID_PERFORMANCE_LIBRARY_NAME "VoidPerformance.a")
else()
    message(FATAL_ERROR "VOID Performance NativeAOT currently supports Windows x64 and Linux x64.")
endif()

set(VOID_PERFORMANCE_PUBLISH_DIR "${CMAKE_BINARY_DIR}/void-performance/${VOID_PERFORMANCE_RID}")

# NativeAOT's Static output is only the managed-code archive. The final native
# executable must also link the framework objects/libraries used by NativeAOT.
# Restore the AOT toolchain now so CMake can locate that exact runtime pack.
if(WIN32 AND MSVC)
    execute_process(
        COMMAND "${DOTNET_EXECUTABLE}" restore
            "${CMAKE_CURRENT_SOURCE_DIR}/managed/Void.Managed/Void.Managed.csproj"
            --runtime "${VOID_PERFORMANCE_RID}"
            -p:PublishAot=true
        RESULT_VARIABLE VOID_AOT_RESTORE_RESULT
    )
    if(NOT VOID_AOT_RESTORE_RESULT EQUAL 0)
        message(FATAL_ERROR "Could not restore the Windows NativeAOT toolchain.")
    endif()

    execute_process(
        COMMAND "${DOTNET_EXECUTABLE}" nuget locals global-packages --list
        OUTPUT_VARIABLE VOID_NUGET_LOCALS
        OUTPUT_STRIP_TRAILING_WHITESPACE
        RESULT_VARIABLE VOID_NUGET_LOCALS_RESULT
    )
    if(NOT VOID_NUGET_LOCALS_RESULT EQUAL 0)
        message(FATAL_ERROR "Could not locate the NuGet global package directory.")
    endif()
    string(REGEX REPLACE "^[^:]+: *" "" VOID_NUGET_GLOBAL_PACKAGES "${VOID_NUGET_LOCALS}")
    string(STRIP "${VOID_NUGET_GLOBAL_PACKAGES}" VOID_NUGET_GLOBAL_PACKAGES)

    # .NET 8 stores the Windows NativeAOT linker inputs under:
    # <NuGet global packages>/runtime.win-x64.microsoft.dotnet.ilcompiler/<version>/sdk
    # They are not located at the package root.
    file(GLOB VOID_AOT_SDK_CANDIDATES LIST_DIRECTORIES true
        "${VOID_NUGET_GLOBAL_PACKAGES}/runtime.win-x64.microsoft.dotnet.ilcompiler/*/sdk"
    )
    list(SORT VOID_AOT_SDK_CANDIDATES COMPARE NATURAL ORDER DESCENDING)

    set(VOID_AOT_SDK_DIR "")
    foreach(candidate_dir IN LISTS VOID_AOT_SDK_CANDIDATES)
        if(EXISTS "${candidate_dir}/dllmain.obj"
            AND EXISTS "${candidate_dir}/bootstrapperdll.obj"
            AND EXISTS "${candidate_dir}/Runtime.WorkstationGC.lib"
            AND EXISTS "${candidate_dir}/eventpipe-disabled.lib"
            AND EXISTS "${candidate_dir}/Runtime.VxsortDisabled.lib"
            AND EXISTS "${candidate_dir}/System.Globalization.Native.Aot.lib"
            AND EXISTS "${candidate_dir}/System.IO.Compression.Native.Aot.lib")
            set(VOID_AOT_SDK_DIR "${candidate_dir}")
            break()
        endif()
    endforeach()

    if(VOID_AOT_SDK_DIR STREQUAL "")
        message(FATAL_ERROR
            "NativeAOT SDK libraries were not found. Expected the .NET 8 toolchain "
            "under '${VOID_NUGET_GLOBAL_PACKAGES}/runtime.win-x64.microsoft.dotnet.ilcompiler/<version>/sdk'."
        )
    endif()

    message(STATUS "Using NativeAOT SDK: ${VOID_AOT_SDK_DIR}")

    # Match the native inputs used by the .NET 8 NativeAOT Windows target.
    set(VOID_AOT_RUNTIME_FILES
        dllmain.obj
        bootstrapperdll.obj
        Runtime.WorkstationGC.lib
        eventpipe-disabled.lib
        Runtime.VxsortDisabled.lib
        System.Globalization.Native.Aot.lib
        System.IO.Compression.Native.Aot.lib
    )
    foreach(runtime_file IN LISTS VOID_AOT_RUNTIME_FILES)
        if(NOT EXISTS "${VOID_AOT_SDK_DIR}/${runtime_file}")
            message(FATAL_ERROR
                "NativeAOT runtime dependency is missing: ${VOID_AOT_SDK_DIR}/${runtime_file}"
            )
        endif()
        list(APPEND VOID_AOT_LINK_INPUTS "${VOID_AOT_SDK_DIR}/${runtime_file}")
    endforeach()
endif()
set(VOID_PERFORMANCE_LIBRARY "${VOID_PERFORMANCE_PUBLISH_DIR}/${VOID_PERFORMANCE_LIBRARY_NAME}")
file(GLOB VOID_PERFORMANCE_CS CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/managed/Void.Managed/*.cs"
)

add_custom_command(
    OUTPUT "${VOID_PERFORMANCE_LIBRARY}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${VOID_PERFORMANCE_PUBLISH_DIR}"
    COMMAND "${DOTNET_EXECUTABLE}" publish
        "${CMAKE_CURRENT_SOURCE_DIR}/managed/Void.Managed/Void.Managed.csproj"
        --configuration Release
        --runtime "${VOID_PERFORMANCE_RID}"
        --self-contained true
        -p:PublishAot=true
        -p:NativeLib=Static
        --output "${VOID_PERFORMANCE_PUBLISH_DIR}"
    COMMAND ${CMAKE_COMMAND}
        -DOUTPUT_FILE="${VOID_PERFORMANCE_LIBRARY}"
        -DPUBLISH_DIR="${VOID_PERFORMANCE_PUBLISH_DIR}"
        -DPLATFORM="${CMAKE_SYSTEM_NAME}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/NormalizeNativeAotOutput.cmake"
    DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/managed/Void.Managed/Void.Managed.csproj"
        ${VOID_PERFORMANCE_CS}
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/NormalizeNativeAotOutput.cmake"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    COMMENT "Compiling VOID Performance C# to a NativeAOT static library"
    VERBATIM
)

add_custom_target(void_performance_aot DEPENDS "${VOID_PERFORMANCE_LIBRARY}")

add_library(void_performance_native STATIC IMPORTED GLOBAL)
set_target_properties(void_performance_native PROPERTIES
    IMPORTED_LOCATION "${VOID_PERFORMANCE_LIBRARY}"
)

add_executable(void-player
    native/void_player_main.cpp
    native/void_performance.cpp
)
add_dependencies(void-player void_performance_aot)
target_compile_features(void-player PRIVATE cxx_std_17)
target_compile_definitions(void-player PRIVATE VOID_PLAYER_VERSION="0.1.0")
target_link_libraries(void-player PRIVATE
    void_ui_runtime
    void_lua_runtime
    void_performance_native
)

set_target_properties(void-player PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<CONFIG>"
)

if(MSVC)
    foreach(target void_lua void_lua_runtime void_ui_runtime void-player)
        set_property(TARGET ${target} PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
        )
    endforeach()
    target_compile_options(void_lua_runtime PRIVATE /W4)
    target_compile_options(void_ui_runtime PRIVATE /W4)
    target_compile_options(void-player PRIVATE /W4)
    # Static NativeAOT requires its runtime archive, native shims, globalization
    # and compression libraries, plus the initialization anchor.
    target_link_libraries(void-player PRIVATE ${VOID_AOT_LINK_INPUTS}
        advapi32 bcrypt crypt32 dbghelp dnsapi iphlpapi kernel32 mswsock ncrypt
        normaliz ntdll ole32 oleaut32 secur32 Synchronization user32 version ws2_32
    )
    target_link_options(void-player PRIVATE
        "/INCLUDE:NativeAOT_StaticInitialization"
        "/NODEFAULTLIB:libucrt.lib"
        "/DEFAULTLIB:ucrt.lib"
        "/INCREMENTAL:NO"
    )
else()
    target_compile_options(void_lua_runtime PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(void_ui_runtime PRIVATE -Wall -Wextra -Wpedantic)
    target_link_libraries(void-player PRIVATE pthread dl m rt z stdc++ gcc_s)
    target_compile_options(void-player PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(NOT DEFINED OUTPUT_FILE OR NOT DEFINED PUBLISH_DIR OR NOT DEFINED PLATFORM)
    message(FATAL_ERROR "NativeAOT output normalization requires OUTPUT_FILE, PUBLISH_DIR and PLATFORM.")
endif()

# Some CMake generators preserve quotes embedded in -D arguments. Remove them
# before using these values as filesystem paths or comparing the platform name.
string(REPLACE "\"" "" OUTPUT_FILE "${OUTPUT_FILE}")
string(REPLACE "\"" "" PUBLISH_DIR "${PUBLISH_DIR}")
string(REPLACE "\"" "" PLATFORM "${PLATFORM}")

if(EXISTS "${OUTPUT_FILE}")
    return()
endif()

if(PLATFORM STREQUAL "Linux")
    set(NATIVE_LIBRARY_NAME "libVoidPerformance.a")
else()
    set(NATIVE_LIBRARY_NAME "VoidPerformance.lib")
endif()

# NativeAOT's MSBuild targets normally place the archive under native/.
# Keep the publish-root fallback for SDK/toolchain versions that flatten it.
set(CANDIDATES
    "${PUBLISH_DIR}/native/${NATIVE_LIBRARY_NAME}"
    "${PUBLISH_DIR}/${NATIVE_LIBRARY_NAME}"
)

foreach(candidate IN LISTS CANDIDATES)
    if(EXISTS "${candidate}")
        configure_file("${candidate}" "${OUTPUT_FILE}" COPYONLY)
        message(STATUS "Using NativeAOT archive: ${candidate}")
        return()
    endif()
endforeach()

message(FATAL_ERROR
    "NativeAOT static library was not found. Expected '${OUTPUT_FILE}' or one of: "
    "${CANDIDATES}. Check the .NET publish log."
)

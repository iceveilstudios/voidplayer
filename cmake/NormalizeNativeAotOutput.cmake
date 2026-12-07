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
    set(CANDIDATE "${PUBLISH_DIR}/libVoidPerformance.a")
else()
    set(CANDIDATE "${PUBLISH_DIR}/VoidPerformance.lib")
endif()

if(NOT EXISTS "${CANDIDATE}")
    message(FATAL_ERROR
        "NativeAOT static library was not found. Expected '${OUTPUT_FILE}'"
        " or compatible output '${CANDIDATE}'. Check the .NET publish log."
    )
endif()

configure_file("${CANDIDATE}" "${OUTPUT_FILE}" COPYONLY)
message(STATUS "Using NativeAOT archive: ${CANDIDATE}")


cmake_minimum_required(VERSION 3.21)

project(WaveGapCalculator VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

# Geode SDK must be provided by the build environment.
if(NOT DEFINED ENV{GEODE_SDK})
    message(FATAL_ERROR
        "Unable to find Geode SDK! "
        "Please define GEODE_SDK environment variable."
    )
endif()

message(STATUS "Found Geode SDK: $ENV{GEODE_SDK}")

# Collect mod source files.
file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
)

if(NOT SOURCES)
    message(FATAL_ERROR "No source files found in src/")
endif()

# Build the Geode mod.
add_library(${PROJECT_NAME} SHARED ${SOURCES})

# Add Geode SDK and configure the mod.
add_subdirectory(
    "$ENV{GEODE_SDK}"
    "${CMAKE_CURRENT_BINARY_DIR}/geode"
)

setup_geode_mod(${PROJECT_NAME})

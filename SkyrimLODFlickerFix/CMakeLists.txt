cmake_minimum_required(VERSION 3.24)

project(
    SkyrimLODFlickerFix
    VERSION 1.0.0
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_INTERPROCEDURAL_OPTIMIZATION ON)
set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_DEBUG OFF)

# MSVC compile options
if(MSVC)
    add_compile_options(
        /utf-8       # Set source and execution character set to UTF-8
        /permissive- # Enforce standards conformance
        /Zc:__cplusplus # Report correct __cplusplus version
    )
endif()

# CommonLibSSE-NG
find_package(CommonLibSSE CONFIG REQUIRED)

# Source files
set(SOURCES
    src/Plugin.cpp
    src/Hooks.cpp
)

set(HEADERS
    src/Hooks.h
    src/PCH.h
    src/Version.h
)

# Create DLL
add_library(${PROJECT_NAME} SHARED
    ${SOURCES}
    ${HEADERS}
)

target_precompile_headers(${PROJECT_NAME} PRIVATE src/PCH.h)

target_include_directories(${PROJECT_NAME} PRIVATE src)

target_link_libraries(${PROJECT_NAME} PRIVATE
    CommonLibSSE::CommonLibSSE
)

# SKSE plugin configuration
if(DEFINED ENV{SKYRIM_MODS_FOLDER})
    set(OUTPUT_FOLDER "$ENV{SKYRIM_MODS_FOLDER}/${PROJECT_NAME}/SKSE/Plugins")
elseif(DEFINED ENV{SKYRIM_FOLDER})
    set(OUTPUT_FOLDER "$ENV{SKYRIM_FOLDER}/Data/SKSE/Plugins")
endif()

if(DEFINED OUTPUT_FOLDER)
    # Copy the DLL and PDB to the output folder
    add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${OUTPUT_FOLDER}"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:${PROJECT_NAME}> "${OUTPUT_FOLDER}"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_PDB_FILE:${PROJECT_NAME}> "${OUTPUT_FOLDER}"
        VERBATIM
    )
endif()

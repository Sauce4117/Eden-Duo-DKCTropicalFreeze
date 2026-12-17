# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.22)
project(dktf_dsmod LANGUAGES C CXX)

if(ANDROID AND NOT ANDROID_STL STREQUAL "c++_static")
    message(FATAL_ERROR "Native DSMod modules must use -DANDROID_STL=c++_static")
endif()

set(_default_eden_root "$ENV{EDEN_SOURCE_ROOT}")
if(NOT _default_eden_root)
    set(_default_eden_root "C:/Users/jhhar/OneDrive/Documents/Projects/eden-duo-build")
endif()
set(EDEN_SOURCE_ROOT "${_default_eden_root}" CACHE PATH "Path to Eden Duo checkout containing src/core/mods/dsmod_module_abi.h")

if(NOT IS_ABSOLUTE "${EDEN_SOURCE_ROOT}")
    get_filename_component(EDEN_SOURCE_ROOT "${EDEN_SOURCE_ROOT}" ABSOLUTE)
endif()

foreach(header IN ITEMS dsmod_module_abi.h dsmod_module_extensions.h modules/dsmod_module_sdk.h)
    if(NOT EXISTS "${EDEN_SOURCE_ROOT}/src/core/mods/${header}")
        message(FATAL_ERROR "Eden Duo SDK header missing: ${EDEN_SOURCE_ROOT}/src/core/mods/${header}")
    endif()
endforeach()

add_library(dsmod-dktf SHARED
    src/main.cpp
    src/memory_reader.cpp
    src/memory_reader.h
    src/ui_renderer.cpp
    src/ui_renderer.h
    src/romfs_assets.cpp
    src/romfs_assets.h
    src/dktf_theme.h
    src/dktf_indices.h
    src/dktf_save_format.h
    "${EDEN_SOURCE_ROOT}/src/core/mods/dsmod_module_abi.h"
    "${EDEN_SOURCE_ROOT}/src/core/mods/dsmod_module_extensions.h"
    "${EDEN_SOURCE_ROOT}/src/core/mods/modules/dsmod_module_sdk.h"
)

target_compile_features(dsmod-dktf PRIVATE cxx_std_20)
target_include_directories(dsmod-dktf PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/src"
    "${EDEN_SOURCE_ROOT}/src"
)

set_target_properties(dsmod-dktf PROPERTIES
    PREFIX ""
    OUTPUT_NAME "0100C1F0051B6000"
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
)

if(MSVC)
    target_link_options(dsmod-dktf PRIVATE
        "/EXPORT:eden_dsmod_get_module"
        "/EXPORT:eden_dsmod_get_extensions"
    )
endif()

if(UNIX AND NOT APPLE)
    set(_exports_script "{\n    global:\n        eden_dsmod_get_module;\n        eden_dsmod_get_extensions;\n    local:\n        *;\n};\n")
    set(_exports_file "${CMAKE_CURRENT_BINARY_DIR}/dsmod-dktf.exports")
    file(GENERATE OUTPUT "${_exports_file}" CONTENT "${_exports_script}")
    target_link_options(dsmod-dktf PRIVATE
        "-Wl,--no-undefined"
        "-Wl,--version-script=${_exports_file}"
    )
    set_property(TARGET dsmod-dktf APPEND PROPERTY LINK_DEPENDS "${_exports_file}")
endif()

if(ANDROID)
    target_link_options(dsmod-dktf PRIVATE "-Wl,--exclude-libs,ALL")
endif()

# Windows-only standalone Visual QA host that loads 0100C1F0051B6000.dll via the
# Eden Duo C ABI and renders full 1240x1080 RGBA8 canvases to PPM/raw frames.
if(WIN32 AND NOT ANDROID)
    add_executable(dktf_qa_host
        src/qa_host.cpp
        src/memory_reader.cpp
        src/ui_renderer.cpp
        src/romfs_assets.cpp
    )
    target_compile_features(dktf_qa_host PRIVATE cxx_std_20)
    target_include_directories(dktf_qa_host PRIVATE
        "${CMAKE_CURRENT_LIST_DIR}/src"
        "${EDEN_SOURCE_ROOT}/src"
    )
endif()

cmake_minimum_required(VERSION 3.20)

project(amf_encoder_plugin VERSION 0.1.0 LANGUAGES CXX)

include(CTest)

if (NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif ()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_path(AMF_INCLUDE_DIR NAMES AMF/core/Factory.h REQUIRED)
find_package(Threads REQUIRED)

set(PLUGIN_BUNDLE_DIR "${CMAKE_BINARY_DIR}/amf_encoder_plugin.dvcp.bundle/Contents/Linux-x86-64")

add_subdirectory(wrapper)

add_library(amf_encoder_plugin SHARED
    amf_encoder.cpp
    amf_encoder.h
    amf_runtime.cpp
    amf_runtime.h
    amf_settings.cpp
    amf_settings.h
    av1_amf_encoder.cpp
    av1_amf_encoder.h
    av1_config.cpp
    av1_config.h
    codec_levels.cpp
    codec_levels.h
    color_info.cpp
    color_info.h
    color_info_host.cpp
    dts_generator.cpp
    dts_generator.h
    encoder_info.h
    h264_config.cpp
    h264_config.h
    h264_amf_encoder.cpp
    h264_amf_encoder.h
    h265_amf_encoder.cpp
    h265_amf_encoder.h
    hevc_config.cpp
    hevc_config.h
    plugin.cpp
    plugin.h
    rgb16_to_p010.cpp
    rgb16_to_p010.h
    row_worker_pool.cpp
    row_worker_pool.h
)

target_compile_definitions(amf_encoder_plugin PRIVATE __STDC_CONSTANT_MACROS)
target_compile_options(amf_encoder_plugin PRIVATE -Wall -Wextra -Wpedantic -Wno-unused-parameter -Wno-unused-variable)
target_include_directories(amf_encoder_plugin PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/wrapper"
)
target_include_directories(amf_encoder_plugin SYSTEM PRIVATE "${AMF_INCLUDE_DIR}")
# The AMF runtime (libamfrt64.so.1) is loaded with dlopen when an export starts,
# so the plugin loads in Resolve even when AMF is missing and can report why.
target_link_libraries(amf_encoder_plugin PRIVATE host_plugin Threads::Threads ${CMAKE_DL_LIBS})

set_target_properties(amf_encoder_plugin PROPERTIES
    PREFIX ""
    SUFFIX ".dvcp"
    BUILD_RPATH "\$ORIGIN"
    INSTALL_RPATH "\$ORIGIN"
)

if (CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_options(amf_encoder_plugin PRIVATE -Wl,--no-undefined -Wl,-Bsymbolic)
    add_custom_command(TARGET amf_encoder_plugin POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${PLUGIN_BUNDLE_DIR}"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "$<TARGET_FILE:amf_encoder_plugin>"
            "${PLUGIN_BUNDLE_DIR}/"
        COMMAND "${CMAKE_STRIP}" --strip-unneeded "$<TARGET_FILE:amf_encoder_plugin>"
        COMMAND "${CMAKE_STRIP}" --strip-unneeded
            "${PLUGIN_BUNDLE_DIR}/$<TARGET_FILE_NAME:amf_encoder_plugin>"
        VERBATIM
    )
endif ()

if (BUILD_TESTING)
    function(add_unit_test name)
        add_executable(${name}_test tests/${name}_test.cpp ${ARGN})
        target_include_directories(${name}_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
        target_compile_options(${name}_test PRIVATE -Wall -Wextra -Wpedantic)
        target_link_libraries(${name}_test PRIVATE Threads::Threads)
        add_test(NAME ${name} COMMAND ${name}_test)
    endfunction()

    add_unit_test(rgb16_to_p010 rgb16_to_p010.cpp row_worker_pool.cpp)
    add_unit_test(hevc_config hevc_config.cpp)
    add_unit_test(h264_config h264_config.cpp)
    add_unit_test(av1_config av1_config.cpp)
    add_unit_test(codec_levels codec_levels.cpp)
    add_unit_test(dts_generator dts_generator.cpp)
    add_unit_test(color_info color_info.cpp)
endif ()

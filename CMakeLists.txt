cmake_minimum_required(VERSION 3.28)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
project(
    AxDoom
    VERSION 0.1.0
)

option(NVRHI_WITH_VULKAN "Enable Vulkan backend" ON)
option(NVRHI_WITH_UTILS "" ON)
option(NVRHI_BUILD_SHARED OFF)
option(NVRHI_WITH_NVAPI OFF)
option(NVRHI_WITH_RTXMU OFF)
option(NVRHI_WITH_SHADER_COMPILER ON)

set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    find_program(MOLD mold)
    if(MOLD)
        add_link_options("-fuse-ld=mold")
    endif()
endif()

find_package(Vulkan QUIET)

if(NOT Vulkan_FOUND)
    if(DEFINED ENV{VULKAN_SDK})
        list(APPEND CMAKE_PREFIX_PATH "$ENV{VULKAN_SDK}")
        find_package(Vulkan QUIET)
    endif()

    if(NOT Vulkan_FOUND)
        if(WIN32)
            set(Vulkan_INCLUDE_DIR "$ENV{VULKAN_SDK}/Include")
            set(Vulkan_LIBRARY "$ENV{VULKAN_SDK}/Lib/vulkan-1.lib")
        endif()

        find_package(Vulkan REQUIRED)
    endif()
endif()

include(FetchContent)

set(AXDOOM_FLUIDSYNTH "FETCH" CACHE STRING "FluidSynth audio library: OFF, LOCAL or FETCH")
set(AXDOOM_XMP        "FETCH" CACHE STRING "libxmp audio library: OFF, LOCAL or FETCH")
set(AXDOOM_MAD        "FETCH" CACHE STRING "libmad audio library: OFF, LOCAL or FETCH")
set(AXDOOM_VORBIS     "FETCH" CACHE STRING "Vorbis audio library: OFF, LOCAL or FETCH")

set_property(CACHE AXDOOM_FLUIDSYNTH PROPERTY STRINGS OFF LOCAL FETCH)
set_property(CACHE AXDOOM_XMP        PROPERTY STRINGS OFF LOCAL FETCH)
set_property(CACHE AXDOOM_MAD        PROPERTY STRINGS OFF LOCAL FETCH)
set_property(CACHE AXDOOM_VORBIS     PROPERTY STRINGS OFF LOCAL FETCH)

foreach(_audio_lib FLUIDSYNTH XMP MAD VORBIS)
    string(TOUPPER "${AXDOOM_${_audio_lib}}" _audio_mode)
    set(AXDOOM_${_audio_lib} "${_audio_mode}")
    if(NOT _audio_mode MATCHES "^(OFF|LOCAL|FETCH)$")
        message(FATAL_ERROR
            "AXDOOM_${_audio_lib} must be one of OFF, LOCAL or FETCH (got '${_audio_mode}')")
    endif()
endforeach()

set(AUDIO_LIBS "")
set(AUDIO_DEFINITIONS "")

# FluidSynth creates an uninstall target which conflicts with GLFW 
# while GLFW only creates its own if one does not already exist
# so we fetch FluidSynth first here :/
if(AXDOOM_FLUIDSYNTH STREQUAL "FETCH")
    set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
    set(enable-framework OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        fluidsynth
        GIT_REPOSITORY https://github.com/FluidSynth/fluidsynth
        GIT_TAG master
        GIT_SUBMODULES gcem signalsmith-audio-basics
    )
    FetchContent_MakeAvailable(fluidsynth)
    unset(BUILD_SHARED_LIBS CACHE)
    if(TARGET fluidsynth)
        set_target_properties(fluidsynth PROPERTIES EXCLUDE_FROM_ALL ON)
    endif()
endif()

FetchContent_Declare(
    fetch_vk_bootstrap
    GIT_REPOSITORY https://github.com/charles-lunarg/vk-bootstrap
    GIT_TAG v1.4.356
)
FetchContent_MakeAvailable(fetch_vk_bootstrap)

FetchContent_Declare(
    fetch_nvrhi
    GIT_REPOSITORY https://github.com/maxnut/NVRHI
    GIT_TAG main
)
FetchContent_MakeAvailable(fetch_nvrhi)

FetchContent_Declare(
    glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG master
)
FetchContent_MakeAvailable(glfw)

FetchContent_Declare(
    spdlog
    GIT_REPOSITORY https://github.com/gabime/spdlog
    GIT_TAG v1.x
)
FetchContent_MakeAvailable(spdlog)

FetchContent_Declare(
    glm
    GIT_REPOSITORY https://github.com/g-truc/glm
    GIT_TAG master
)
FetchContent_MakeAvailable(glm)

FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui
    GIT_TAG 9b4eb24cee2071e61dc1f9ef3e5228097cdde720 #docking v1.92.9
)
FetchContent_MakeAvailable(imgui)

FetchContent_Declare(
    unordered_dense
    GIT_REPOSITORY https://github.com/martinus/unordered_dense
    GIT_TAG main
)
FetchContent_MakeAvailable(unordered_dense)

set(ZLIB_BUILD_TESTING OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    zlib
    GIT_REPOSITORY https://github.com/madler/zlib/
    GIT_TAG master
)
FetchContent_MakeAvailable(zlib)

if(AXDOOM_FLUIDSYNTH STREQUAL "LOCAL")
    find_package(FluidSynth CONFIG QUIET)
    if(NOT FluidSynth_FOUND)
        find_package(FluidSynth REQUIRED)
    endif()
    list(APPEND AUDIO_LIBS FluidSynth::libfluidsynth)
    list(APPEND AUDIO_DEFINITIONS HAVE_FLUIDSYNTH)
elseif(AXDOOM_FLUIDSYNTH STREQUAL "FETCH")
    list(APPEND AUDIO_LIBS libfluidsynth)
    list(APPEND AUDIO_DEFINITIONS HAVE_FLUIDSYNTH)
endif()

if(AXDOOM_XMP STREQUAL "LOCAL")
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(XMP REQUIRED IMPORTED_TARGET libxmp)
    list(APPEND AUDIO_LIBS PkgConfig::XMP)
    list(APPEND AUDIO_DEFINITIONS HAVE_XMP)
elseif(AXDOOM_XMP STREQUAL "FETCH")
    # We only consume the static lib (xmp_static), so skip the shared build.
    set(BUILD_STATIC ON  CACHE BOOL "" FORCE)
    set(BUILD_SHARED OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        libxmp
        GIT_REPOSITORY https://github.com/libxmp/libxmp
        GIT_TAG master
    )
    FetchContent_MakeAvailable(libxmp)
    set_target_properties(xmp_static PROPERTIES
        ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib/xmp"
    )
    list(APPEND AUDIO_LIBS xmp_static)
    list(APPEND AUDIO_DEFINITIONS HAVE_XMP)
endif()

if(AXDOOM_MAD STREQUAL "LOCAL")
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(MAD REQUIRED IMPORTED_TARGET mad)
    list(APPEND AUDIO_LIBS PkgConfig::MAD)
    list(APPEND AUDIO_DEFINITIONS HAVE_MAD)
elseif(AXDOOM_MAD STREQUAL "FETCH")
    FetchContent_Declare(
        libmad
        GIT_REPOSITORY https://github.com/markjeee/libmad
        GIT_TAG master
    )
    FetchContent_MakeAvailable(libmad)

    add_library(libmad STATIC
        ${libmad_SOURCE_DIR}/timer.c
        ${libmad_SOURCE_DIR}/synth.c
        ${libmad_SOURCE_DIR}/stream.c
        ${libmad_SOURCE_DIR}/bit.c
        ${libmad_SOURCE_DIR}/decoder.c
        ${libmad_SOURCE_DIR}/fixed.c
        ${libmad_SOURCE_DIR}/frame.c
        ${libmad_SOURCE_DIR}/huffman.c
        ${libmad_SOURCE_DIR}/layer3.c
        ${libmad_SOURCE_DIR}/layer12.c
    )

    if(EXISTS "${libmad_SOURCE_DIR}/version")
        file(RENAME
            "${libmad_SOURCE_DIR}/version"
            "${libmad_SOURCE_DIR}/libmad_version"
        )
    endif()

    target_include_directories(libmad PUBLIC
        ${libmad_SOURCE_DIR}
    )

    target_compile_definitions(libmad PUBLIC
        FPM_64BIT
        HAVE_ASSERT_H
    )

    list(APPEND AUDIO_LIBS libmad)
    list(APPEND AUDIO_DEFINITIONS HAVE_MAD)
endif()

if(AXDOOM_VORBIS STREQUAL "LOCAL")
    if(WIN32)
        find_package(Vorbis CONFIG REQUIRED)
        list(APPEND AUDIO_LIBS Vorbis::vorbis Vorbis::vorbisfile)
    else()
        find_package(PkgConfig REQUIRED)
        pkg_check_modules(VORBIS REQUIRED IMPORTED_TARGET vorbisfile)
        list(APPEND AUDIO_LIBS PkgConfig::VORBIS)
    endif()
    list(APPEND AUDIO_DEFINITIONS HAVE_VORBIS)
elseif(AXDOOM_VORBIS STREQUAL "FETCH")
    set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        ogg
        GIT_REPOSITORY https://github.com/xiph/ogg
        GIT_TAG master
    )
    FetchContent_MakeAvailable(ogg)

    FetchContent_Declare(
        vorbis
        GIT_REPOSITORY https://github.com/xiph/vorbis
        GIT_TAG master
    )
    FetchContent_MakeAvailable(vorbis)

    list(APPEND AUDIO_LIBS vorbis vorbisfile)
    list(APPEND AUDIO_DEFINITIONS HAVE_VORBIS)
endif()

file(GLOB_RECURSE sources
    src/*.cpp
    src/*.c
    include/spirv-reflect/spirv_reflect.c
    include/raudio/raudio.c
    ${imgui_SOURCE_DIR}/imgui_demo.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/imgui.cpp
)

if(WIN32)
    set(sources
        ${sources}
        icons.rc
    )
endif()

add_executable(AxDoom
    ${sources}
)

target_compile_definitions(AxDoom PRIVATE NVRHI_WITH_VULKAN=1 UUID_SYSTEM_GENERATOR=1)
target_compile_definitions(AxDoom PRIVATE USE_VK=1 VULKAN_HPP_DISPATCH_LOADER_DYNAMIC=1)
target_compile_definitions(AxDoom PRIVATE RAUDIO_STANDALONE SUPPORT_MODULE_RAUDIO)
target_compile_definitions(AxDoom PUBLIC GLM_ENABLE_EXPERIMENTAL=1)
target_compile_definitions(nvrhi PRIVATE USE_VK=1 VULKAN_HPP_DISPATCH_LOADER_DYNAMIC=1)
target_compile_definitions(nvrhi_vk PRIVATE USE_VK=1 VULKAN_HPP_DISPATCH_LOADER_DYNAMIC=1)

if(APPLE OR UNIX)
    set(DXC_LIB "$ENV{VULKAN_SDK}/lib/libdxcompiler.so")
else()
    target_compile_definitions(AxDoom PRIVATE NOMINMAX)
    set(DXC_LIB "$ENV{VULKAN_SDK}/Lib/dxcompiler.lib")
    set(DXC_DLL "$ENV{VULKAN_SDK}/Bin/dxcompiler.dll")
endif()

configure_file(
    ${CMAKE_SOURCE_DIR}/project_info.hpp.in
    ${CMAKE_BINARY_DIR}/generated/project_info.hpp
    @ONLY
)

target_include_directories(AxDoom PRIVATE include src ${imgui_SOURCE_DIR} ${glm_SOURCE_DIR} ${Vulkan_INCLUDE_DIRS} ${CMAKE_BINARY_DIR}/generated)

target_link_libraries(AxDoom PRIVATE
    nvrhi_vk 
    nvrhi
    spdlog::spdlog
    glfw
    unordered_dense::unordered_dense
    vk-bootstrap::vk-bootstrap
    Vulkan::Vulkan
    ${DXC_LIB}
    ZLIB::ZLIB
    ${AUDIO_LIBS}
)

target_precompile_headers(AxDoom PRIVATE
    "$<$<COMPILE_LANGUAGE:CXX>:${CMAKE_SOURCE_DIR}/src/pch.hpp>"
)

target_compile_definitions(AxDoom PRIVATE
    $<$<CONFIG:Debug>:AXDOOM_DEBUG>
    ${AUDIO_DEFINITIONS}
)

# target_compile_options(AxDoom PRIVATE
#     -fsanitize=address,undefined
#     -fno-omit-frame-pointer
# )

# target_link_options(AxDoom PRIVATE
#     -fsanitize=address,undefined
# )

install(TARGETS AxDoom)

if(WIN32)
    add_custom_command(TARGET AxDoom POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${DXC_DLL}"
        "$<TARGET_FILE_DIR:AxDoom>"
    )
endif()

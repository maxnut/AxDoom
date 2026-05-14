cmake_minimum_required(VERSION 3.20)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

project(doom-render)

add_subdirectory(../Hatta hatta-build)

file(GLOB_RECURSE SOURCES src/*.cpp)

add_executable(doom-render
${SOURCES}
)

target_include_directories(doom-render PRIVATE 
src
include
)

find_package(ZLIB REQUIRED)

target_link_libraries(doom-render
    hatta
    ZLIB::ZLIB
)

install(TARGETS doom-render)
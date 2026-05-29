cmake_minimum_required(VERSION 3.20)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

project(dsda++)

add_subdirectory(../Hatta hatta-build)

file(GLOB_RECURSE SOURCES src/*.cpp)

add_executable(dsda++
${SOURCES}
)

target_include_directories(dsda++ PRIVATE 
src
include
)

FetchContent_Declare(
    zlib
    GIT_REPOSITORY https://github.com/madler/zlib/
    GIT_TAG master
)
FetchContent_MakeAvailable(zlib)

target_link_libraries(dsda++
    hatta
    ZLIB::ZLIB
)

install(TARGETS dsda++)
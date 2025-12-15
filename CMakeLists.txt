cmake_minimum_required(VERSION 3.16)
project(itmoloops LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_custom_target(copy_compile_commands ALL
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${CMAKE_BINARY_DIR}/compile_commands.json
            ${CMAKE_SOURCE_DIR}/compile_commands.json
    DEPENDS ${CMAKE_BINARY_DIR}/compile_commands.json
)


if(APPLE)
  set(CMAKE_OSX_ARCHITECTURES arm64)
endif()

enable_testing()

add_subdirectory(lib)
add_subdirectory(bin)
add_subdirectory(tests)

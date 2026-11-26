cmake_minimum_required(VERSION 3.5)

project (scheme)

if(DEFINED ENV{ONLINE_JUDGE})
    add_definitions(-DONLINE_JUDGE)
endif()

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# Remove custom output path settings, use default build directory

set(SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/src/interpreter.cpp
)

add_executable(code ${SOURCES})

# Set C++ standard
set_target_properties(code PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
)

target_compile_options(code
  PRIVATE
    -O2 -Wall -Wextra
)

cmake_minimum_required(VERSION 3.15)
project(APIGateway VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Threads REQUIRED)

# Include directories
include_directories(${CMAKE_SOURCE_DIR}/include)
include_directories(${CMAKE_SOURCE_DIR}/include/asio)

# Gateway executable
file(GLOB_RECURSE GATEWAY_SOURCES "src/*.cpp")
add_executable(api_gateway ${GATEWAY_SOURCES})

# Define ASIO standalone macro
target_compile_definitions(api_gateway PUBLIC ASIO_STANDALONE)

target_link_libraries(api_gateway
    Threads::Threads
)

if(WIN32)
    target_link_libraries(api_gateway ws2_32 mswsock)
endif()

# Compiler warnings
if(MSVC)
    target_compile_options(api_gateway PRIVATE /W4)
else()
    target_compile_options(api_gateway PRIVATE -Wall -Wextra -pedantic)
endif()

# Print build information
message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "C++ Standard: ${CMAKE_CXX_STANDARD}")

cmake_minimum_required(VERSION 3.15)
project(APIGateway VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Find Boost with required components
find_package(Boost 1.70 REQUIRED COMPONENTS system thread)
find_package(Threads REQUIRED)

# Include directories
include_directories(${CMAKE_SOURCE_DIR}/include)
include_directories(${Boost_INCLUDE_DIRS})

# Gateway executable
file(GLOB_RECURSE GATEWAY_SOURCES "src/*.cpp")
add_executable(api_gateway ${GATEWAY_SOURCES})

target_link_libraries(api_gateway
    ${Boost_LIBRARIES}
    Threads::Threads
)

# Compiler warnings
if(MSVC)
    target_compile_options(api_gateway PRIVATE /W4)
else()
    target_compile_options(api_gateway PRIVATE -Wall -Wextra -pedantic)
endif()

# Installation
install(TARGETS api_gateway DESTINATION bin)
install(FILES config/gateway_config.json DESTINATION etc)

# Print build information
message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "C++ Standard: ${CMAKE_CXX_STANDARD}")
message(STATUS "Boost version: ${Boost_VERSION}")

cmake_minimum_required(VERSION 3.20)
project(BriansFurnishings VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include_directories(include)

add_executable(brians_furnishings
    src/main.cpp
    src/FurnishingSpec.cpp
    src/RoomLayout.cpp
)

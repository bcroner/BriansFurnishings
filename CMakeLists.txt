cmake_minimum_required(VERSION 3.20)
project(BriansFurnishings VERSION 0.3.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)

add_library(BriansFurnishings SHARED
    src/FurnishingSpec.cpp
    src/RoomLayout.cpp
    src/BriansFurnishingsCAPI.cpp
)

target_include_directories(BriansFurnishings PUBLIC include)

set_target_properties(BriansFurnishings PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION 0
    MACOSX_RPATH ON
    INSTALL_NAME_DIR "@rpath"
)

add_executable(brians_furnishings src/main.cpp)
target_link_libraries(brians_furnishings PRIVATE BriansFurnishings)

install(TARGETS BriansFurnishings
    LIBRARY DESTINATION lib
)
install(FILES include/BriansFurnishingsCAPI.h
    DESTINATION include
)

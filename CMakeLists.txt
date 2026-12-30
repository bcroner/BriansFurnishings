cmake_minimum_required(VERSION 3.20)
project(BriansFurnishings VERSION 0.5.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)

find_package(Threads REQUIRED)

set(BRIANSDB_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../BriansDB" CACHE PATH "Path to BriansDB")
set(BF_SOURCES
    src/FurnishingSpec.cpp
    src/RoomLayout.cpp
    src/BriansFurnishingsCAPI.cpp
)

if(EXISTS "${BRIANSDB_DIR}/src/igdc_engine.cpp")
    message(STATUS "Linking BriansDB IGDC Compression Engine from ${BRIANSDB_DIR}")
    add_library(bf_libsais STATIC "${BRIANSDB_DIR}/third_party/libsais/libsais.c")
    set_target_properties(bf_libsais PROPERTIES POSITION_INDEPENDENT_CODE ON)
    set_source_files_properties("${BRIANSDB_DIR}/third_party/libsais/libsais.c" PROPERTIES COMPILE_OPTIONS "-w")
    list(APPEND BF_SOURCES "${BRIANSDB_DIR}/src/igdc_engine.cpp")
    set(BF_HAS_IGDC ON)
else()
    message(STATUS "BriansDB not found at ${BRIANSDB_DIR}; building standalone BDB serializer")
    set(BF_HAS_IGDC OFF)
endif()

add_library(BriansFurnishings SHARED ${BF_SOURCES})
target_compile_definitions(BriansFurnishings PRIVATE BF_BUILDING_DLL=1)
target_include_directories(BriansFurnishings PUBLIC include)

if(BF_HAS_IGDC)
    target_compile_definitions(BriansFurnishings PRIVATE BF_HAS_IGDC=1)
    target_include_directories(BriansFurnishings PRIVATE "${BRIANSDB_DIR}/include" "${BRIANSDB_DIR}/third_party/libsais")
    target_link_libraries(BriansFurnishings PRIVATE bf_libsais Threads::Threads)
endif()

set_target_properties(BriansFurnishings PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION 0
    MACOSX_RPATH ON
    INSTALL_NAME_DIR "@rpath"
    WINDOWS_EXPORT_ALL_SYMBOLS OFF
)

add_executable(brians_furnishings src/main.cpp)
target_link_libraries(brians_furnishings PRIVATE BriansFurnishings)

if(WIN32)
    add_custom_command(TARGET brians_furnishings POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:BriansFurnishings>
        $<TARGET_FILE_DIR:brians_furnishings>
    )
endif()

install(TARGETS BriansFurnishings RUNTIME DESTINATION bin LIBRARY DESTINATION lib ARCHIVE DESTINATION lib)
install(FILES include/BriansFurnishingsCAPI.h DESTINATION include)

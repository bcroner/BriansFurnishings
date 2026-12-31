cmake_minimum_required(VERSION 3.20)
project(BriansFurnishings VERSION 0.6.0 LANGUAGES C CXX)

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
    src/Materials.cpp
    src/FurnitureDesign.cpp
    src/DesignTemplates.cpp
    src/DesignMesh.cpp
    src/DesignChecks.cpp
    src/DesignFiles.cpp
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

# The C++ core. The shared library wraps it in a C API; the Furniture Studio and
# the tests use it directly.
add_library(BriansFurnishingsCore STATIC ${BF_SOURCES})
set_target_properties(BriansFurnishingsCore PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_compile_features(BriansFurnishingsCore PUBLIC cxx_std_20)
target_compile_definitions(BriansFurnishingsCore PRIVATE BF_BUILDING_DLL=1)
target_include_directories(BriansFurnishingsCore PUBLIC include)
if(BF_HAS_IGDC)
    target_compile_definitions(BriansFurnishingsCore PRIVATE BF_HAS_IGDC=1)
    target_include_directories(BriansFurnishingsCore PRIVATE "${BRIANSDB_DIR}/include" "${BRIANSDB_DIR}/third_party/libsais")
    target_link_libraries(BriansFurnishingsCore PRIVATE bf_libsais Threads::Threads)
endif()

add_library(BriansFurnishings SHARED src/BriansFurnishingsCAPI.cpp)
target_compile_definitions(BriansFurnishings PRIVATE BF_BUILDING_DLL=1)
target_include_directories(BriansFurnishings PUBLIC include)
target_link_libraries(BriansFurnishings PRIVATE BriansFurnishingsCore)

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

# The Furniture Studio is the design workspace inside the BriansGameEngine editor.
# It is built when the engine includes this project, which supplies the UI library.
if(TARGET imgui_lib AND TARGET glm::glm AND NOT WIN32)
    add_subdirectory(studio)
endif()

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    enable_testing()
    add_executable(design_test tests/design_test.cpp)
    target_link_libraries(design_test PRIVATE BriansFurnishingsCore BriansFurnishings)
    if(MSVC)
        target_compile_definitions(design_test PRIVATE _USE_MATH_DEFINES)
        add_custom_command(TARGET design_test POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:BriansFurnishings> $<TARGET_FILE_DIR:design_test>)
    endif()
    add_test(NAME design_test COMMAND design_test)
endif()

install(TARGETS BriansFurnishings RUNTIME DESTINATION bin LIBRARY DESTINATION lib ARCHIVE DESTINATION lib)
install(FILES include/BriansFurnishingsCAPI.h DESTINATION include)

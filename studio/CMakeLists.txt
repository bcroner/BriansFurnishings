# Fonts are compiled in, so the editor needs no data files beside it.
function(bf_embed_font file symbol out)
    file(READ "${file}" hex HEX)
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," bytes "${hex}")
    file(WRITE "${out}.tmp" "extern const unsigned char ${symbol}[] = {${bytes}};\nextern const unsigned int ${symbol}Size = sizeof(${symbol});\n")
    execute_process(COMMAND ${CMAKE_COMMAND} -E copy_if_different "${out}.tmp" "${out}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${file}")
endfunction()
bf_embed_font("${CMAKE_CURRENT_SOURCE_DIR}/fonts/Figtree-Regular.ttf" kFigtreeRegular "${CMAKE_CURRENT_BINARY_DIR}/FigtreeRegular.cpp")
bf_embed_font("${CMAKE_CURRENT_SOURCE_DIR}/fonts/Figtree-SemiBold.ttf" kFigtreeSemiBold "${CMAKE_CURRENT_BINARY_DIR}/FigtreeSemiBold.cpp")

add_library(BriansFurnitureStudio STATIC
    FurnitureStudio.cpp
    StudioRenderer.cpp
    StudioWidgets.cpp
    "${CMAKE_CURRENT_BINARY_DIR}/FigtreeRegular.cpp"
    "${CMAKE_CURRENT_BINARY_DIR}/FigtreeSemiBold.cpp"
)
target_include_directories(BriansFurnitureStudio PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(BriansFurnitureStudio PUBLIC BriansFurnishingsCore imgui_lib glm::glm)
# The engine loads OpenGL through glad everywhere except macOS; share its loader.
if(TARGET BriansEngineCore)
    target_link_libraries(BriansFurnitureStudio PRIVATE BriansEngineCore)
endif()
if(MSVC)
    target_compile_options(BriansFurnitureStudio PRIVATE /utf-8)
endif()
if(APPLE)
    target_compile_definitions(BriansFurnitureStudio PRIVATE GL_SILENCE_DEPRECATION)
endif()

add_library(Nexium_Editor_Gizmo STATIC)
add_library(Nexium::Editor::Gizmo ALIAS Nexium_Editor_Gizmo)
target_sources(Nexium_Editor_Gizmo
    PRIVATE SceneGizmo.cpp
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS "${PROJECT_SOURCE_DIR}/sources"
        FILES SceneGizmo.h
)
target_link_libraries(Nexium_Editor_Gizmo
    PUBLIC
    Core::ImGui
    imguizmo::imguizmo
    glm
    PRIVATE
    Nexium::World::Base
)
target_precompile_headers(Nexium_Editor_Gizmo PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../EditorPCH.h")

nexium_configure_target(Nexium_Editor_Gizmo)
add_dependencies(Nexium_Editor_Gizmo CodeGenerator)

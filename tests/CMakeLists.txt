file(GLOB_RECURSE CPP_SOURCES "*.cpp")
set_source_files_properties(${CPP_SOURCES} PROPERTIES LANGUAGE CXX)

add_executable(Nexium_Tests ${CPP_SOURCES})
target_precompile_headers(Nexium_Tests PRIVATE TestPCH.h)
target_include_directories(Nexium_Tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(Nexium_Tests PRIVATE
    gtest
    Nexium::Fundamental::Base
    Nexium::Fundamental::ECS
    Nexium::Subsystem::AssetsManager
    Nexium::Runtime::Base
    Nexium::World::Animation
    Nexium::Editor::Base
    imguizmo::imguizmo
)
add_dependencies(Nexium_Tests CodeGenerator)

# Tests write scene files here, not into the repository. The folder also differs from `data/`, so
# code that mixes up the two fails.
nexium_set_game_assets_dir(Nexium_Tests "${CMAKE_CURRENT_BINARY_DIR}/game-data")

nexium_configure_target(Nexium_Tests)

cmake_minimum_required(VERSION 3.30)

project(DinoGame VERSION 1.0 LANGUAGES CXX)

file(GLOB_RECURSE CPP_SOURCES "*.cpp")
set_source_files_properties(${CPP_SOURCES} PROPERTIES LANGUAGE CXX)

file(GLOB_RECURSE HEADERS "*.h")

# Configuring this folder on its own leaves a build/ here, with CMake's compiler checks in it.
list(FILTER CPP_SOURCES EXCLUDE REGEX "^${CMAKE_CURRENT_SOURCE_DIR}/build/")
list(FILTER HEADERS EXCLUDE REGEX "^${CMAKE_CURRENT_SOURCE_DIR}/build/")

add_executable(DinoGame ${CPP_SOURCES} ${HEADERS})
target_link_libraries(DinoGame PRIVATE
    "$<LINK_LIBRARY:WHOLE_ARCHIVE,Nexium::Editor::Base>"
)

# The game's own assets are in assets/; data/ is a link to the engine's data/.
nexium_set_project_dir(DinoGame "${CMAKE_CURRENT_SOURCE_DIR}")
nexium_set_game_assets_dir(DinoGame "${CMAKE_CURRENT_SOURCE_DIR}/game-data")

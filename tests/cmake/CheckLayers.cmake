# Add real consumer compile/link/run checks to a build without enabling the
# unmigrated Nexium_Tests target:
# cmake -S . -B build -DCMAKE_PROJECT_Nexium_INCLUDE=<absolute-path-to-this-file>
# cmake --build build --target Nexium_CheckLayers
function(nexium_add_layer_checks)
    set(_directory "${PROJECT_BINARY_DIR}/cmake-layer-checks")
    file(MAKE_DIRECTORY "${_directory}")
    file(WRITE "${_directory}/Foundation.cpp" [=[
#include "Foundation/Configs.h"
#include "Foundation/BaseLog.h"
#include "Foundation/Interfaces/DataStream.h"
int main() { return Foundation::Config::Path::projectAbsPath.empty(); }
]=])
    file(WRITE "${_directory}/Graphics.cpp" [=[
#include "Platform/Graphics/Graphics.h"
int main() { return GL_NO_ERROR != 0; }
]=])
    file(WRITE "${_directory}/Input.cpp" [=[
#include "Foundation/Configs.h"
#include "Platform/Input/Window.h"
#include "Platform/Input/InputDevices/Keyboard.h"
#include "Platform/Input/InputDevices/Mouse.h"
int main() {
    return Foundation::Config::Path::projectAbsPath.empty()
        || !RInternal::GetClassFieldsAsMap({}).empty();
}
]=])
    file(WRITE "${_directory}/RawBackend.cpp" [=[
#include "RawBackend/Image.h"
#include "RawBackend/IDrawable.h"
int main() {
    RawBackend::Image image;
    return !image.isEmpty() || !RInternal::GetClassFieldsAsMap({}).empty();
}
]=])

    file(WRITE "${_directory}/ProjectDir.cpp" [=[
#include "Foundation/Configs.h"
int main() {
    const std::filesystem::path expected = CHECK_PROJECT_DIR;
    return Foundation::Config::Path::projectAbsPath != expected
        || Foundation::Config::Path::data != expected / "data";
}
]=])

    foreach(_layer IN ITEMS Foundation Graphics Input RawBackend ProjectDir)
        add_executable(Nexium_Check${_layer} EXCLUDE_FROM_ALL "${_directory}/${_layer}.cpp")
    endforeach()
    target_link_libraries(Nexium_CheckFoundation PRIVATE Nexium::Foundation::Base)
    target_link_libraries(Nexium_CheckGraphics PRIVATE Nexium::Platform::Graphics)
    target_link_libraries(Nexium_CheckInput PRIVATE Nexium::Platform::Input)
    target_link_libraries(Nexium_CheckRawBackend PRIVATE Nexium::RawBackend::Common)
    target_link_libraries(Nexium_CheckProjectDir PRIVATE Nexium::Foundation::Base)
    target_compile_definitions(Nexium_CheckProjectDir PRIVATE CHECK_PROJECT_DIR="${_directory}")
    nexium_set_project_dir(Nexium_CheckProjectDir "${_directory}")

    add_custom_target(Nexium_CheckGeneratedHeaders
        COMMAND "${CMAKE_COMMAND}"
        "-DNEXIUM_SOURCE_DIR=${PROJECT_SOURCE_DIR}"
        "-DCHECK_DIR=${PROJECT_BINARY_DIR}/cmake-generated-header-checks"
        -P "${PROJECT_SOURCE_DIR}/tests/cmake/CheckGeneratedHeaders.cmake"
        VERBATIM
    )

    add_custom_target(Nexium_CheckLayers
        COMMAND "$<TARGET_FILE:Nexium_CheckFoundation>"
        COMMAND "$<TARGET_FILE:Nexium_CheckGraphics>"
        COMMAND "$<TARGET_FILE:Nexium_CheckInput>"
        COMMAND "$<TARGET_FILE:Nexium_CheckRawBackend>"
        COMMAND "$<TARGET_FILE:Nexium_CheckProjectDir>"
        DEPENDS Nexium_CheckFoundation Nexium_CheckGraphics Nexium_CheckInput Nexium_CheckRawBackend
        Nexium_CheckProjectDir
        Nexium_CheckGeneratedHeaders
        COMMENT "Checking public layer dependencies and runtime linkage"
        VERBATIM
    )
endfunction()

cmake_language(DEFER CALL nexium_add_layer_checks)

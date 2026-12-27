foreach(flag OVERRIDE_CXX_FLAGS INTERPROCEDURAL_OPTIMIZATION ENABLE_ALL_WARNINGS ENABLE_INSTALL
 GENERATE_DEBUG_SYMBOLS FLOATING_POINT_EXCEPTIONS_ENABLED USE_AVX USE_AVX2 USE_FMADD USE_F16C
 USE_LZCNT USE_TZCNT USE_SSE4_1 USE_SSE4_2 DEBUG_RENDERER_IN_DEBUG_AND_RELEASE PROFILER_IN_DEBUG_AND_RELEASE)
  set(${flag} OFF CACHE BOOL "" FORCE)
endforeach()
set(CPP_RTTI_ENABLED ON CACHE BOOL "" FORCE)
add_subdirectory(third_party/jolt/Build EXCLUDE_FROM_ALL)
set(ui third_party/imgui)
add_library(studio_deps STATIC
 ${ui}/imgui.cpp ${ui}/imgui_widgets.cpp ${ui}/imgui_draw.cpp ${ui}/imgui_tables.cpp
 ${ui}/misc/cpp/imgui_stdlib.cpp
 ${ui}/backends/imgui_impl_glfw.cpp ${ui}/backends/imgui_impl_opengl3.cpp ${ui}/backends/imgui_impl_vulkan.cpp
 third_party/gizmo/src/ImGuizmo.cpp third_party/volk/volk.c third_party/glad/src/gl.c
 engine/assets/Dependencies.c)
target_compile_definitions(studio_deps PUBLIC GLFW_INCLUDE_NONE IMGUI_IMPL_VULKAN_USE_VOLK NOMINMAX)
target_include_directories(studio_deps SYSTEM PUBLIC ${ui} ${ui}/backends ${ui}/misc/cpp third_party/gizmo/src
 third_party/volk third_party/vulkan/include third_party/glad/include third_party/glm
 third_party/json/single_include third_party/miniaudio third_party/cgltf)
target_link_libraries(studio_deps PUBLIC glfw ${CMAKE_DL_LIBS})
set_target_properties(Jolt PROPERTIES CXX_STANDARD 20)
set_property(TARGET Jolt PROPERTY PRECOMPILE_HEADERS "<type_traits>;<algorithm>;<utility>;<Jolt/Jolt.h>")
add_library(studio STATIC engine/scene/Scene.cpp engine/renderer/Vulkan.cpp engine/renderer/OpenGL.cpp)
target_link_libraries(studio PUBLIC nexus studio_deps Jolt)
target_sources(studio PRIVATE engine/renderer/Geometry.cpp engine/physics/Jolt.cpp)
target_sources(studio PRIVATE engine/scripting/Scripts.cpp)
add_library(NexusScripts SHARED samples/Scripts.cpp)
target_compile_features(NexusScripts PRIVATE cxx_std_20)
target_include_directories(NexusScripts PRIVATE engine third_party/glm)
set_target_properties(NexusScripts PROPERTIES PREFIX "")
if(MINGW)
  target_link_options(NexusScripts PRIVATE -static)
endif()
target_sources(studio PRIVATE engine/audio/Audio.cpp)
target_sources(studio PRIVATE engine/platform/Studio.cpp)
target_compile_definitions(studio PRIVATE NEXUS_SUFFIX="${CMAKE_SHARED_LIBRARY_SUFFIX}")
add_executable(NexusPlayer runtime/Player.cpp)
target_link_libraries(NexusPlayer PRIVATE studio)
add_dependencies(NexusPlayer NexusScripts)
if(BUILD_TESTING)
 add_executable(StudioTests tests/StudioTests.cpp)
 target_link_libraries(StudioTests PRIVATE studio GTest::gtest_main)
 target_compile_definitions(StudioTests PRIVATE NEXUS_LIBRARY="$<TARGET_FILE:NexusScripts>" NEXUS_TRIANGLE="${PROJECT_SOURCE_DIR}/assets/Triangle.gltf")
 add_dependencies(StudioTests NexusScripts)
 gtest_discover_tests(StudioTests)
endif()
add_executable(NexusEditor editor/EditorApp.cpp editor/panels/Objects.cpp editor/panels/Assets.cpp editor/gizmo/Viewport.cpp)
target_include_directories(NexusEditor PRIVATE editor)
target_link_libraries(NexusEditor PRIVATE studio)
add_dependencies(NexusEditor NexusScripts)
find_program(GLSLANG NAMES glslang glslangValidator HINTS "${PROJECT_SOURCE_DIR}/.tools/bin")
if(GLSLANG)
 add_custom_target(NexusShaders
 COMMAND "${GLSLANG}" -V -DSHADOW_PASS assets/lighting.comp -o assets/shadow.spv
 COMMAND "${GLSLANG}" -V -DGEOMETRY_PASS assets/lighting.comp -o assets/geometry.spv
 COMMAND "${GLSLANG}" -V assets/lighting.comp -o assets/lighting.spv
 COMMAND "${GLSLANG}" -V assets/post.comp -o assets/post.spv
 WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}" VERBATIM)
endif()
install(TARGETS NexusPlayer NexusScripts RUNTIME DESTINATION . LIBRARY DESTINATION .)
install(DIRECTORY assets DESTINATION .)
target_sources(studio PRIVATE engine/animation/Rig.cpp)
target_include_directories(studio_deps SYSTEM PUBLIC third_party/stb)

target_sources(NexusEditor PRIVATE editor/panels/Preview.cpp)
include(cmake/Licenses.cmake)
add_subdirectory(games/Shift13)

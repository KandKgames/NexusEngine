set(out "${CMAKE_BINARY_DIR}/Shift13")
add_executable(Shift13 EXCLUDE_FROM_ALL Main.cpp)
target_link_libraries(Shift13 PRIVATE studio)
set_target_properties(Shift13 PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${out}$<0:>")
add_dependencies(Shift13 NexusScripts)
add_custom_target(ShiftAssets
 COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}" "-DOUT=${out}/assets" "-DCOMPILER=${GLSLANG}" -P "${CMAKE_CURRENT_SOURCE_DIR}/Shaders.cmake"
 COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:NexusScripts>" "${out}/"
 COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/Level.scene" "${out}/assets/Studio.scene"
 VERBATIM)
add_dependencies(Shift13 ShiftAssets)
add_executable(ShiftTests EXCLUDE_FROM_ALL Tests.cpp)
target_link_libraries(ShiftTests PRIVATE studio)

openrac_add_mod(lieutenant_boss MANIFEST openrac-mod.json SOURCES src/lieutenant_boss.cpp)
# openrac_add_mod packages the library, the README and the licence; the sounds and meshes go in here.
add_custom_command(TARGET lieutenant_boss POST_BUILD
  COMMAND "${CMAKE_COMMAND}" -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/assets"
          "${CMAKE_BINARY_DIR}/package/lieutenant_boss/assets"
  VERBATIM)

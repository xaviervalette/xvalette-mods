openrac_add_mod(calm_camera MANIFEST openrac-mod.json SOURCES src/calm_camera.cpp)
target_include_directories(calm_camera PRIVATE ../shared)
# std::bit_cast (src/see_through.h); the SDK builds as C++17 otherwise.
set_target_properties(calm_camera PROPERTIES CXX_STANDARD 20)

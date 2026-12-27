openrac_add_mod(wrench_run MANIFEST openrac-mod.json SOURCES src/wrench_run.cpp)
target_include_directories(wrench_run PRIVATE ../shared)

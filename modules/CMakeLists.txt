# One folder per effect/instrument (CLAUDE.md §6). Each module is a static
# library on top of nightrig_core; nightrig_modules aggregates them + registry.
add_library(nightrig_eq STATIC eq/src/NightrigEq.cpp)
target_include_directories(nightrig_eq PUBLIC eq/include)
target_link_libraries(nightrig_eq PUBLIC nightrig_core)
nightrig_set_warnings(nightrig_eq)

add_library(nightrig_modules STATIC registry/src/Registry.cpp)
target_include_directories(nightrig_modules PUBLIC registry/include)
target_link_libraries(nightrig_modules PUBLIC nightrig_eq)
nightrig_set_warnings(nightrig_modules)

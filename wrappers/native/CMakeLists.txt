# Auralune Studio native module: a shared library with a stable C ABI.
add_library(nightrig_native SHARED src/NightrigNative.cpp)
target_include_directories(nightrig_native PUBLIC include)
target_link_libraries(nightrig_native PRIVATE nightrig_modules)
target_compile_definitions(nightrig_native PRIVATE NIGHTRIG_NATIVE_BUILD=1)
set_target_properties(nightrig_native PROPERTIES CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON
                      OUTPUT_NAME "AuraluneNightrig")
nightrig_set_warnings(nightrig_native)

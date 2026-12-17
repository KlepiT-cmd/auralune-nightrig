add_library(nightrig_wav STATIC Wav.cpp)
target_include_directories(nightrig_wav PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(nightrig_wav PUBLIC cxx_std_20)

add_executable(nightrig-render main.cpp)
target_link_libraries(nightrig-render PRIVATE nightrig_modules nightrig_wav)
nightrig_set_warnings(nightrig-render)

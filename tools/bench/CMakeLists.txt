add_executable(nightrig-bench main.cpp)
target_link_libraries(nightrig-bench PRIVATE nightrig_modules)
nightrig_set_warnings(nightrig-bench)

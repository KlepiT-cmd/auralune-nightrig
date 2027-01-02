add_executable(nightrig_tests
    TestMain.cpp test_core.cpp test_state.cpp test_eq.cpp test_golden.cpp test_amp.cpp test_pedals.cpp test_keysfx.cpp test_drumfx.cpp test_vocalfx.cpp test_bass.cpp test_acousticfx.cpp test_shared.cpp)
target_link_libraries(nightrig_tests PRIVATE nightrig_modules)
target_compile_definitions(nightrig_tests PRIVATE NIGHTRIG_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/golden"
                                          NIGHTRIG_PRESET_DIR="${PROJECT_SOURCE_DIR}/presets")
add_test(NAME fft COMMAND nightrig_tests "fft")
add_test(NAME biquad COMMAND nightrig_tests "biquad")
add_test(NAME convolver COMMAND nightrig_tests "convolver")
add_test(NAME smoother COMMAND nightrig_tests "smoother")
add_test(NAME output_stage COMMAND nightrig_tests "output stage")
add_test(NAME analysis COMMAND nightrig_tests "analysis")
add_test(NAME params COMMAND nightrig_tests "params")
add_test(NAME state COMMAND nightrig_tests "state")
add_test(NAME eq COMMAND nightrig_tests "eq:")
add_test(NAME circuit COMMAND nightrig_tests "circuit:")
add_test(NAME amp COMMAND nightrig_tests "amp:")
add_test(NAME pedals COMMAND nightrig_tests "pedals:")
add_test(NAME keysfx COMMAND nightrig_tests "keysfx:")
add_test(NAME drumfx COMMAND nightrig_tests "drumfx:")
add_test(NAME vocalfx COMMAND nightrig_tests "vocalfx:")
add_test(NAME bass COMMAND nightrig_tests "bass:")
add_test(NAME acousticfx COMMAND nightrig_tests "acousticfx:")
add_test(NAME shared COMMAND nightrig_tests "shared:")
add_test(NAME golden COMMAND nightrig_tests "golden")

# Separate binary: it replaces global operator new to count allocations.
add_executable(nightrig_realtime_tests TestMain.cpp test_realtime.cpp)
target_link_libraries(nightrig_realtime_tests PRIVATE nightrig_modules)
add_test(NAME realtime COMMAND nightrig_realtime_tests)

if(TARGET nightrig_native)
    add_executable(nightrig_native_tests TestMain.cpp test_native.cpp)
    target_link_libraries(nightrig_native_tests PRIVATE nightrig_native)
    add_test(NAME native_abi COMMAND nightrig_native_tests)
    if(WIN32)
        # Windows finds DLLs next to the .exe only; without this the test cannot start
        # (a "DLL not found" dialog blocks it until the CI job times out).
        add_custom_command(TARGET nightrig_native_tests POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:nightrig_native> $<TARGET_FILE_DIR:nightrig_native_tests>)
    endif()
endif()

# End-to-end: the CLI renders with every factory preset.
if(TARGET nightrig-render)
    add_test(NAME render_cli COMMAND nightrig-render --list)
endif()

# RD-H1: nightrig-render reports a failed state save with a non-zero exit code.
if(TARGET nightrig-render)
    add_executable(nightrig_render_cli_tests TestMain.cpp test_render_cli.cpp)
    target_link_libraries(nightrig_render_cli_tests PRIVATE nightrig_wav)
    target_compile_definitions(nightrig_render_cli_tests PRIVATE NIGHTRIG_RENDER_EXE="$<TARGET_FILE:nightrig-render>")
    add_dependencies(nightrig_render_cli_tests nightrig-render)
    add_test(NAME render_cli_errors COMMAND nightrig_render_cli_tests)
endif()

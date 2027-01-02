# JUCE format wrappers. Enabled with -DNIGHTRIG_BUILD_PLUGINS=ON.
#   JUCE:  -DNIGHTRIG_JUCE_PATH=/path/to/JUCE   (otherwise fetched, tag below)
#   CLAP:  -DNIGHTRIG_BUILD_CLAP=ON              (clap-juce-extensions, fetched)
#   AAX:   -DNIGHTRIG_AAX_SDK_PATH=/path/to/aax  (never committed, CLAUDE.md §2.4)
include(FetchContent)

set(NIGHTRIG_JUCE_PATH "" CACHE PATH "Local JUCE checkout (optional)")
set(NIGHTRIG_JUCE_TAG "8.0.6" CACHE STRING "JUCE tag fetched when no local path is given")
set(NIGHTRIG_AAX_SDK_PATH "" CACHE PATH "AAX SDK location (owner machine only)")
option(NIGHTRIG_BUILD_CLAP "Also build CLAP via clap-juce-extensions" ON)

if(NIGHTRIG_JUCE_PATH)
    add_subdirectory(${NIGHTRIG_JUCE_PATH} ${CMAKE_BINARY_DIR}/juce EXCLUDE_FROM_ALL)
else()
    FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG ${NIGHTRIG_JUCE_TAG} GIT_SHALLOW ON)
    FetchContent_MakeAvailable(juce)
endif()

set(NIGHTRIG_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND NIGHTRIG_FORMATS AU)
endif()
if(NIGHTRIG_AAX_SDK_PATH AND (APPLE OR WIN32))
    juce_set_aax_sdk_path(${NIGHTRIG_AAX_SDK_PATH})
    list(APPEND NIGHTRIG_FORMATS AAX)
endif()

if(NIGHTRIG_BUILD_CLAP)
    FetchContent_Declare(clap_juce_extensions GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
                         GIT_TAG main GIT_SHALLOW ON)
    FetchContent_MakeAvailable(clap_juce_extensions)
endif()

juce_add_binary_data(nightrig_assets SOURCES
    ${PROJECT_SOURCE_DIR}/ui/assets/icons/auralune-nightrig-icon-128.png
    ${PROJECT_SOURCE_DIR}/ui/assets/icons/auralune-nightrig-icon-512.png)

file(GLOB NIGHTRIG_BASS_PRESETS CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/presets/bass/*.nrpreset)
juce_add_binary_data(nightrig_bass_presets HEADER_NAME BassPresetData.h NAMESPACE BassPresetData SOURCES ${NIGHTRIG_BASS_PRESETS})
file(GLOB NIGHTRIG_KEYS_PRESETS CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/presets/keysfx/*.nrpreset)
juce_add_binary_data(nightrig_keys_presets HEADER_NAME KeysPresetData.h NAMESPACE KeysPresetData SOURCES ${NIGHTRIG_KEYS_PRESETS})
file(GLOB NIGHTRIG_DRUM_PRESETS CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/presets/drumfx/*.nrpreset)
juce_add_binary_data(nightrig_drum_presets HEADER_NAME DrumPresetData.h NAMESPACE DrumPresetData SOURCES ${NIGHTRIG_DRUM_PRESETS})
file(GLOB NIGHTRIG_VOCAL_PRESETS CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/presets/vocalfx/*.nrpreset)
juce_add_binary_data(nightrig_vocal_presets HEADER_NAME VocalPresetData.h NAMESPACE VocalPresetData SOURCES ${NIGHTRIG_VOCAL_PRESETS})
file(GLOB NIGHTRIG_ACOUSTIC_PRESETS CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/presets/acousticfx/*.nrpreset)
juce_add_binary_data(nightrig_acoustic_presets HEADER_NAME AcousticPresetData.h NAMESPACE AcousticPresetData SOURCES ${NIGHTRIG_ACOUSTIC_PRESETS})

add_library(nightrig_ui STATIC ${PROJECT_SOURCE_DIR}/ui/juce/NightrigLookAndFeel.cpp)
target_include_directories(nightrig_ui PUBLIC ${PROJECT_SOURCE_DIR}/ui/include ${PROJECT_SOURCE_DIR}/ui/juce)
target_link_libraries(nightrig_ui PUBLIC juce::juce_gui_basics)
target_compile_definitions(nightrig_ui PUBLIC JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0)

# nightrig_add_plugin(<target> NAME <product> CODE <4cc> ENTRY <cpp> VST3 <categories> AAX <category> CLAP <features>)
function(nightrig_add_plugin target)
    cmake_parse_arguments(P "" "NAME;CODE;ENTRY;AAX" "VST3;CLAP" ${ARGN})
    juce_add_plugin(${target}
        PRODUCT_NAME "${P_NAME}"
        COMPANY_NAME "Auralune"
        BUNDLE_ID "com.auralune.nightrig.${P_CODE}"
        PLUGIN_MANUFACTURER_CODE Aurl
        PLUGIN_CODE ${P_CODE}
        FORMATS ${NIGHTRIG_FORMATS}
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS TRUE
        COPY_PLUGIN_AFTER_BUILD FALSE
        ICON_BIG ${PROJECT_SOURCE_DIR}/ui/assets/icons/auralune-nightrig-icon-512.png
        ICON_SMALL ${PROJECT_SOURCE_DIR}/ui/assets/icons/auralune-nightrig-icon-128.png
        VST3_CATEGORIES ${P_VST3}
        AU_MAIN_TYPE kAudioUnitType_Effect
        AAX_CATEGORY ${P_AAX})
    target_sources(${target} PRIVATE ${P_ENTRY}
        ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/src/NightrigProcessor.cpp
        ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/src/AcousticEditor.cpp
        ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/src/AmpEditor.cpp
        ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/src/BassEditor.cpp
        ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/src/DrumsEditor.cpp
        ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/src/EditorParts.cpp
        ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/src/KeysEditor.cpp
        ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/src/EqEditor.cpp
        ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/src/VocalsEditor.cpp)
    target_compile_definitions(${target} PUBLIC
        JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0)
    target_link_libraries(${target} PRIVATE nightrig_modules nightrig_ui nightrig_assets nightrig_bass_presets nightrig_keys_presets nightrig_drum_presets nightrig_vocal_presets nightrig_acoustic_presets
        juce::juce_audio_utils juce::juce_audio_processors
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
    if(NIGHTRIG_BUILD_CLAP)
        clap_juce_extensions_plugin(TARGET ${target} CLAP_ID "com.auralune.nightrig.${P_CODE}" CLAP_FEATURES ${P_CLAP})
    endif()
endfunction()

nightrig_add_plugin(NightrigEQ NAME "Nightrig EQ" CODE NrEq
                    ENTRY ${CMAKE_CURRENT_SOURCE_DIR}/src/PluginEntry_Eq.cpp
                    VST3 Fx EQ AAX AAX_ePlugInCategory_EQ CLAP audio-effect equalizer stereo)
nightrig_add_plugin(NightrigAmp NAME "Nightrig Amp" CODE NrAm
                    ENTRY ${CMAKE_CURRENT_SOURCE_DIR}/src/PluginEntry_Amp.cpp
                    VST3 Fx Distortion AAX AAX_ePlugInCategory_Harmonic CLAP audio-effect distortion stereo)
nightrig_add_plugin(NightrigBass NAME "Nightrig Bass" CODE NrBa
                    ENTRY ${CMAKE_CURRENT_SOURCE_DIR}/src/PluginEntry_Bass.cpp
                    VST3 Fx Distortion AAX AAX_ePlugInCategory_Harmonic CLAP audio-effect distortion stereo)
nightrig_add_plugin(NightrigKeysFX NAME "Nightrig Keys FX" CODE NrKf
                    ENTRY ${CMAKE_CURRENT_SOURCE_DIR}/src/PluginEntry_Keys.cpp
                    VST3 Fx Modulation AAX AAX_ePlugInCategory_Modulation CLAP audio-effect multi-effects stereo)
nightrig_add_plugin(NightrigDrumFX NAME "Nightrig Drum FX" CODE NrDf
                    ENTRY ${CMAKE_CURRENT_SOURCE_DIR}/src/PluginEntry_Drums.cpp
                    VST3 Fx Dynamics AAX AAX_ePlugInCategory_Dynamics CLAP audio-effect multi-effects drum stereo)
nightrig_add_plugin(NightrigVocalFX NAME "Nightrig Vocal FX" CODE NrVf
                    ENTRY ${CMAKE_CURRENT_SOURCE_DIR}/src/PluginEntry_Vocals.cpp
                    VST3 Fx "Pitch Shift" AAX AAX_ePlugInCategory_PitchShift CLAP audio-effect multi-effects pitch-shifter stereo)
nightrig_add_plugin(NightrigAcousticFX NAME "Nightrig Acoustic FX" CODE NrAc
                    ENTRY ${CMAKE_CURRENT_SOURCE_DIR}/src/PluginEntry_Acoustic.cpp
                    VST3 Fx Modulation AAX AAX_ePlugInCategory_Modulation CLAP audio-effect multi-effects stereo)

option(NIGHTRIG_BUILD_WRAPPER_TESTS "Build the wrapper/editor tests (ctest)" OFF)
if(NIGHTRIG_BUILD_WRAPPER_TESTS)
    enable_testing()
    juce_add_console_app(nightrig_wrapper_tests PRODUCT_NAME "nightrig_wrapper_tests")
    target_sources(nightrig_wrapper_tests PRIVATE ${PROJECT_SOURCE_DIR}/tests/test_wrapper.cpp
        src/NightrigProcessor.cpp src/AcousticEditor.cpp src/AmpEditor.cpp src/BassEditor.cpp src/DrumsEditor.cpp src/EditorParts.cpp src/EqEditor.cpp src/KeysEditor.cpp src/VocalsEditor.cpp)
    target_include_directories(nightrig_wrapper_tests PRIVATE src ${PROJECT_SOURCE_DIR}/tests)
    target_compile_definitions(nightrig_wrapper_tests PRIVATE JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0)
    target_link_libraries(nightrig_wrapper_tests PRIVATE nightrig_modules nightrig_ui nightrig_assets nightrig_bass_presets nightrig_keys_presets nightrig_drum_presets nightrig_vocal_presets nightrig_acoustic_presets
        juce::juce_audio_utils juce::juce_audio_processors juce::juce_recommended_config_flags)
    add_test(NAME wrapper COMMAND nightrig_wrapper_tests)

    # NR-02 sidechain pointers, NR-03 latency thread, NR-04 state without audio.
    # Own binary: it pumps the message loop (modal loops) to let the latency timer run.
    juce_add_console_app(nightrig_wrapper_fix_tests PRODUCT_NAME "nightrig_wrapper_fix_tests")
    target_sources(nightrig_wrapper_fix_tests PRIVATE ${PROJECT_SOURCE_DIR}/tests/test_wrapper_fixes.cpp
        src/NightrigProcessor.cpp src/AcousticEditor.cpp src/AmpEditor.cpp src/BassEditor.cpp src/DrumsEditor.cpp src/EditorParts.cpp src/EqEditor.cpp src/KeysEditor.cpp src/VocalsEditor.cpp)
    target_include_directories(nightrig_wrapper_fix_tests PRIVATE src ${PROJECT_SOURCE_DIR}/tests)
    target_compile_definitions(nightrig_wrapper_fix_tests PRIVATE JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(nightrig_wrapper_fix_tests PRIVATE nightrig_modules nightrig_ui nightrig_assets nightrig_bass_presets nightrig_keys_presets nightrig_drum_presets nightrig_vocal_presets nightrig_acoustic_presets
        juce::juce_audio_utils juce::juce_audio_processors juce::juce_recommended_config_flags)
    add_test(NAME wrapper_fixes COMMAND nightrig_wrapper_fix_tests)
endif()

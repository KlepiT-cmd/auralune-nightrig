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

add_library(nightrig_ui STATIC ${PROJECT_SOURCE_DIR}/ui/juce/NightrigLookAndFeel.cpp)
target_include_directories(nightrig_ui PUBLIC ${PROJECT_SOURCE_DIR}/ui/include ${PROJECT_SOURCE_DIR}/ui/juce)
target_link_libraries(nightrig_ui PUBLIC juce::juce_gui_basics)
target_compile_definitions(nightrig_ui PUBLIC JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0)

# nightrig_add_plugin(<target> MODULE <id> NAME <product> CODE <4cc> ENTRY <cpp>)
function(nightrig_add_plugin target)
    cmake_parse_arguments(P "" "MODULE;NAME;CODE;ENTRY" "" ${ARGN})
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
        VST3_CATEGORIES Fx EQ
        AU_MAIN_TYPE kAudioUnitType_Effect
        AAX_CATEGORY AAX_ePlugInCategory_EQ)
    target_sources(${target} PRIVATE ${P_ENTRY}
        ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/src/NightrigProcessor.cpp
        ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/src/EqEditor.cpp)
    target_compile_definitions(${target} PUBLIC
        JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0)
    target_link_libraries(${target} PRIVATE nightrig_modules nightrig_ui nightrig_assets
        juce::juce_audio_utils juce::juce_audio_processors
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
    if(NIGHTRIG_BUILD_CLAP)
        clap_juce_extensions_plugin(TARGET ${target} CLAP_ID "com.auralune.nightrig.${P_CODE}" CLAP_FEATURES audio-effect equalizer stereo)
    endif()
endfunction()

nightrig_add_plugin(NightrigEQ MODULE nightrig.eq NAME "Nightrig EQ" CODE NrEq
                    ENTRY ${CMAKE_CURRENT_SOURCE_DIR}/src/PluginEntry_Eq.cpp)

# Wrapper tests (NR-02 sidechain pointers, NR-03 latency thread, NR-04 state
# without audio). Console app, no DAW; run in CI after the plugin build.
juce_add_console_app(nightrig_wrapper_tests PRODUCT_NAME "nightrig_wrapper_tests")
target_sources(nightrig_wrapper_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/WrapperTests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/NightrigProcessor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/EqEditor.cpp)
target_include_directories(nightrig_wrapper_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_definitions(nightrig_wrapper_tests PRIVATE
    JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0)
target_link_libraries(nightrig_wrapper_tests PRIVATE nightrig_modules nightrig_ui nightrig_assets
    juce::juce_audio_utils juce::juce_audio_processors
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

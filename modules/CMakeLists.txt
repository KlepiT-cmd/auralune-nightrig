# One folder per effect/instrument (CLAUDE.md §6). Each module is a static
# library on top of nightrig_core; nightrig_modules aggregates them + registry.
add_library(nightrig_eq STATIC eq/src/NightrigEq.cpp)
target_include_directories(nightrig_eq PUBLIC eq/include)
target_link_libraries(nightrig_eq PUBLIC nightrig_core)
nightrig_set_warnings(nightrig_eq)

add_library(nightrig_pedals STATIC pedals/src/BassFx.cpp pedals/src/DriveSection.cpp pedals/src/FrontPedals.cpp pedals/src/HybridFx.cpp pedals/src/RotarySpeaker.cpp pedals/src/SpacePedals.cpp)
target_include_directories(nightrig_pedals PUBLIC pedals/include)
target_link_libraries(nightrig_pedals PUBLIC nightrig_core)
nightrig_set_warnings(nightrig_pedals)

add_library(nightrig_amp STATIC
    amp/src/CabModel.cpp
    amp/src/CabStage.cpp
    amp/src/HeadEngine.cpp
    amp/src/HeadModel.cpp
    amp/src/NightrigAmp.cpp)
target_include_directories(nightrig_amp PUBLIC amp/include)
target_link_libraries(nightrig_amp PUBLIC nightrig_core nightrig_pedals)
nightrig_set_warnings(nightrig_amp)

add_library(nightrig_bass STATIC bass/src/BassModels.cpp bass/src/NightrigBass.cpp)
target_include_directories(nightrig_bass PUBLIC bass/include)
target_link_libraries(nightrig_bass PUBLIC nightrig_core nightrig_pedals nightrig_amp)
nightrig_set_warnings(nightrig_bass)

add_library(nightrig_keysfx STATIC keysfx/src/KeyVoice.cpp keysfx/src/NightrigKeysFx.cpp)
target_include_directories(nightrig_keysfx PUBLIC keysfx/include)
target_link_libraries(nightrig_keysfx PUBLIC nightrig_core nightrig_pedals)
nightrig_set_warnings(nightrig_keysfx)

add_library(nightrig_drumfx STATIC drumfx/src/DrumVoice.cpp drumfx/src/HitLayer.cpp drumfx/src/NightrigDrumFx.cpp)
target_include_directories(nightrig_drumfx PUBLIC drumfx/include)
target_link_libraries(nightrig_drumfx PUBLIC nightrig_core nightrig_pedals)
nightrig_set_warnings(nightrig_drumfx)

add_library(nightrig_acousticfx STATIC acousticfx/src/AcousticVoice.cpp acousticfx/src/BodyFx.cpp acousticfx/src/EnsembleFx.cpp acousticfx/src/NightrigAcousticFx.cpp)
target_include_directories(nightrig_acousticfx PUBLIC acousticfx/include)
target_link_libraries(nightrig_acousticfx PUBLIC nightrig_core nightrig_pedals)
nightrig_set_warnings(nightrig_acousticfx)

add_library(nightrig_vocalfx STATIC vocalfx/src/NightrigVocalFx.cpp vocalfx/src/PitchEngine.cpp vocalfx/src/VocalVoice.cpp vocalfx/src/VoiceFx.cpp)
target_include_directories(nightrig_vocalfx PUBLIC vocalfx/include)
target_link_libraries(nightrig_vocalfx PUBLIC nightrig_core nightrig_pedals)
nightrig_set_warnings(nightrig_vocalfx)

add_library(nightrig_modules STATIC registry/src/Registry.cpp)
target_include_directories(nightrig_modules PUBLIC registry/include)
target_link_libraries(nightrig_modules PUBLIC nightrig_eq nightrig_amp nightrig_bass nightrig_keysfx nightrig_drumfx nightrig_vocalfx nightrig_acousticfx)
nightrig_set_warnings(nightrig_modules)

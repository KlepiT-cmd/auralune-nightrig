#include "NightrigProcessor.h"
#include "nightrig/vocalfx/NightrigVocalFx.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new nightrig::juce_wrapper::NightrigProcessor(nightrig::vocalfx::NightrigVocalFx::kModuleId);
}

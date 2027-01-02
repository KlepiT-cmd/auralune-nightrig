#include "NightrigProcessor.h"
#include "nightrig/acousticfx/NightrigAcousticFx.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new nightrig::juce_wrapper::NightrigProcessor(nightrig::acousticfx::NightrigAcousticFx::kModuleId);
}

#include "NightrigProcessor.h"
#include "nightrig/drumfx/NightrigDrumFx.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new nightrig::juce_wrapper::NightrigProcessor(nightrig::drumfx::NightrigDrumFx::kModuleId);
}

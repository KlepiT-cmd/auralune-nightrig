#include "NightrigProcessor.h"
#include "nightrig/keysfx/NightrigKeysFx.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new nightrig::juce_wrapper::NightrigProcessor(nightrig::keysfx::NightrigKeysFx::kModuleId);
}

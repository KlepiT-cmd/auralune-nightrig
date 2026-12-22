#include "NightrigProcessor.h"
#include "nightrig/amp/NightrigAmp.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new nightrig::juce_wrapper::NightrigProcessor(nightrig::amp::NightrigAmp::kModuleId);
}

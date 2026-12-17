#include "NightrigProcessor.h"
#include "nightrig/eq/NightrigEq.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new nightrig::juce_wrapper::NightrigProcessor(nightrig::eq::NightrigEq::kModuleId);
}

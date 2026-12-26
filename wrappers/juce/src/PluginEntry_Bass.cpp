#include "NightrigProcessor.h"
#include "nightrig/bass/NightrigBass.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new nightrig::juce_wrapper::NightrigProcessor(nightrig::bass::NightrigBass::kModuleId);
}

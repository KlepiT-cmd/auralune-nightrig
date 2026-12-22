#include "NightrigProcessor.h"
#include "EqEditor.h"
#include "nightrig/eq/NightrigEq.h"
#include "nightrig/modules/Registry.h"

#include <array>

namespace nightrig::juce_wrapper {

/** Background thread for non-real-time module work (kernel design, IR/sample loading). */
class NightrigProcessor::Worker : public juce::Thread {
public:
    explicit Worker(Module& m) : juce::Thread("Nightrig worker"), m_(m) {}
    ~Worker() override { stopThread(2000); }
    void run() override {
        while (!threadShouldExit()) {
            m_.updateNonRealtime();
            wait(15);
        }
    }
private:
    Module& m_;
};

juce::AudioProcessor::BusesProperties NightrigProcessor::makeBuses(const Module& m) {
    auto props = BusesProperties()
        .withInput("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput("Output", juce::AudioChannelSet::stereo(), true);
    if (m.supportsSidechain()) props = props.withInput("Sidechain", juce::AudioChannelSet::stereo(), false);
    return props;
}

NightrigProcessor::NightrigProcessor(const std::string& moduleId) : NightrigProcessor(createModule(moduleId)) {}

NightrigProcessor::NightrigProcessor(std::unique_ptr<Module> m)
    : juce::AudioProcessor(makeBuses(*m)), module_(std::move(m)) {
    auto& store = module_->params();
    for (int i = 0; i < store.size(); ++i) {
        const auto& s = store.spec(i);
        const juce::ParameterID pid(s.id, 1);
        juce::RangedAudioParameter* p = nullptr;
        const auto attrs = juce::AudioParameterFloatAttributes().withLabel(s.unit).withAutomatable(s.automatable);
        switch (s.kind) {
            case ParamKind::Bool:
                p = new juce::AudioParameterBool(pid, s.name, s.def >= 0.5f);
                break;
            case ParamKind::Choice: {
                juce::StringArray choices;
                for (const auto& c : s.choices) choices.add(c);
                p = new juce::AudioParameterChoice(pid, s.name, choices, static_cast<int>(s.def));
                break;
            }
            case ParamKind::Float: {
                const ParamSpec spec = s;
                juce::NormalisableRange<float> range(s.min, s.max,
                    [spec](float, float, float n) { return spec.fromNormalised(n); },
                    [spec](float, float, float v) { return spec.toNormalised(v); });
                p = new juce::AudioParameterFloat(pid, s.name, range, s.def,
                    attrs.withStringFromValueFunction([spec](float v, int) { return juce::String(spec.toText(v)); }));
                break;
            }
        }
        addParameter(p);
        params_.push_back(p);
    }
    worker_ = std::make_unique<Worker>(*module_);
    startTimerHz(30); // latency reporting on the message thread (NR-03)
}

NightrigProcessor::~NightrigProcessor() { stopTimer(); worker_.reset(); }

void NightrigProcessor::pushHostParamsToModule() const noexcept {
    for (size_t i = 0; i < params_.size(); ++i)
        module_->params().set(static_cast<int>(i), params_[i]->convertFrom0to1(params_[i]->getValue()));
}

void NightrigProcessor::timerCallback() {
    // The module publishes its latency through an atomic the moment the new
    // latency takes effect; setLatencySamples() notifies listeners under a
    // lock, so it must never run on the audio thread (CLAUDE.md §6).
    const int lat = module_->latencySamples();
    if (lat != getLatencySamples()) setLatencySamples(lat);
}

juce::RangedAudioParameter* NightrigProcessor::parameterFor(const std::string& id) const {
    const int i = module_->params().indexOf(id);
    return i >= 0 ? params_[static_cast<size_t>(i)] : nullptr;
}

bool NightrigProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (layouts.getMainInputChannelSet() != out) return false;
    if (layouts.inputBuses.size() > 1) {
        const auto sc = layouts.getChannelSet(true, 1);
        if (!sc.isDisabled() && sc != juce::AudioChannelSet::mono() && sc != juce::AudioChannelSet::stereo()) return false;
    }
    return true;
}

void NightrigProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    // prepare() reallocates module memory: stop the worker first, restart after.
    worker_->stopThread(2000);
    pushHostParamsToModule();
    module_->prepare(sampleRate, juce::jmax(16, samplesPerBlock), juce::jmax(1, getMainBusNumOutputChannels()));
    setLatencySamples(module_->latencySamples());
    worker_->startThread(juce::Thread::Priority::low);
}

void NightrigProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    // Host parameters -> lock-free module store (no allocation).
    pushHostParamsToModule();

    auto main = getBusBuffer(buffer, true, 0);
    const int nIn = getMainBusNumInputChannels(), nOut = getMainBusNumOutputChannels();
    for (int c = nIn; c < nOut; ++c) buffer.clear(c, 0, buffer.getNumSamples());

    ProcessContext ctx;
    ctx.channels = main.getArrayOfWritePointers();
    ctx.numChannels = main.getNumChannels();
    ctx.numSamples = buffer.getNumSamples();
    ctx.offline = isNonRealtime();
    // NR-02: the bus view owns the channel-pointer array, so it must outlive process().
    // Copy the pointers into a fixed array that lives for the whole call.
    std::array<const float*, 2> scPtrs{};
    if (getBusCount(true) > 1 && getBus(true, 1)->isEnabled()) {
        const auto sc = getBusBuffer(buffer, true, 1);
        const int nsc = juce::jmin(sc.getNumChannels(), static_cast<int>(scPtrs.size()));
        for (int c = 0; c < nsc; ++c) scPtrs[static_cast<size_t>(c)] = sc.getReadPointer(c);
        if (nsc > 0) {
            ctx.sidechain = scPtrs.data();
            ctx.numSidechainChannels = nsc;
        }
    }
    module_->process(ctx);
    // Latency changes are reported by timerCallback() on the message thread (NR-03).
}

void NightrigProcessor::getStateInformation(juce::MemoryBlock& dest) {
    const auto text = saveStateText(); // host params snapshot, even with audio stopped (NR-04)
    dest.replaceAll(text.data(), text.size());
}

void NightrigProcessor::setStateInformation(const void* data, int size) {
    loadStateText(std::string(static_cast<const char*>(data), static_cast<size_t>(size)));
}

bool NightrigProcessor::loadStateText(const std::string& text) {
    auto scratch = createModule(module_->moduleId());
    if (!scratch->loadState(text).ok) return false;
    for (size_t i = 0; i < params_.size(); ++i)
        params_[i]->setValueNotifyingHost(params_[i]->convertTo0to1(scratch->params().get(static_cast<int>(i))));
    pushHostParamsToModule(); // module store matches at once, not only after the next block (NR-04)
    return true;
}

juce::AudioProcessorEditor* NightrigProcessor::createEditor() {
    if (dynamic_cast<eq::NightrigEq*>(module_.get()) != nullptr) return new EqEditor(*this);
    return new juce::GenericAudioProcessorEditor(*this);
}

} // namespace nightrig::juce_wrapper

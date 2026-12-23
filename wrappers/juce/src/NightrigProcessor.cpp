#include "NightrigProcessor.h"
#include "AmpEditor.h"
#include "BassEditor.h"
#include "EqEditor.h"
#include "DrumsEditor.h"
#include "KeysEditor.h"
#include "nightrig/amp/NightrigAmp.h"
#include "nightrig/eq/NightrigEq.h"
#include "nightrig/modules/Registry.h"
#include <juce_audio_formats/juce_audio_formats.h>

namespace nightrig::juce_wrapper {

/** Background thread for non-real-time module work (kernel design, IR/sample loading). */
class NightrigProcessor::Worker : public juce::Thread {
public:
    explicit Worker(NightrigProcessor& p) : juce::Thread("Nightrig worker"), p_(p) {}
    ~Worker() override { stopThread(2000); }
    void run() override {
        while (!threadShouldExit()) {
            {
                const juce::ScopedLock lock(p_.workerLock_);
                // Offline renders update in processBlock instead, so that every bounce is identical.
                if (!p_.isNonRealtime()) p_.module_->updateNonRealtime();
            }
            wait(15);
        }
    }
private:
    NightrigProcessor& p_;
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
    worker_ = std::make_unique<Worker>(*this);
    gestureStart_.assign(params_.size(), 0.0f);
    for (auto* p : params_) p->addListener(this);
}

NightrigProcessor::~NightrigProcessor() {
    for (auto* p : params_) p->removeListener(this);
    worker_.reset();
}

juce::RangedAudioParameter* NightrigProcessor::parameterFor(const std::string& id) const {
    const int i = module_->params().indexOf(id);
    return i >= 0 ? params_[static_cast<size_t>(i)] : nullptr;
}

bool NightrigProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    // Mono in, stereo out: a mono guitar track with the stereo room (modules without sidechain).
    const bool widening = !module_->supportsSidechain() && layouts.getMainInputChannelSet() == juce::AudioChannelSet::mono()
                          && out == juce::AudioChannelSet::stereo();
    if (layouts.getMainInputChannelSet() != out && !widening) return false;
    if (layouts.inputBuses.size() > 1) {
        const auto sc = layouts.getChannelSet(true, 1);
        if (!sc.isDisabled() && sc != juce::AudioChannelSet::mono() && sc != juce::AudioChannelSet::stereo()) return false;
    }
    return true;
}

void NightrigProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    // prepare() reallocates module memory: stop the worker first, restart after.
    worker_->stopThread(2000);
    for (size_t i = 0; i < params_.size(); ++i)
        module_->params().set(static_cast<int>(i), params_[i]->convertFrom0to1(params_[i]->getValue()));
    module_->prepare(sampleRate, juce::jmax(16, samplesPerBlock), juce::jmax(1, getMainBusNumOutputChannels()));
    setLatencySamples(module_->latencySamples());
    worker_->startThread(juce::Thread::Priority::low);
}

void NightrigProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    // Host parameters -> lock-free module store (no allocation).
    for (size_t i = 0; i < params_.size(); ++i)
        module_->params().set(static_cast<int>(i), params_[i]->convertFrom0to1(params_[i]->getValue()));

    if (isNonRealtime()) { const juce::ScopedLock lock(workerLock_); module_->updateNonRealtime(); }

    const int nIn = getMainBusNumInputChannels(), nOut = getMainBusNumOutputChannels();
    for (int c = nIn; c < nOut; ++c) {
        if (nIn == 1) buffer.copyFrom(c, 0, buffer, 0, 0, buffer.getNumSamples());
        else buffer.clear(c, 0, buffer.getNumSamples());
    }
    auto main = getBusBuffer(buffer, false, 0);

    ProcessContext ctx;
    ctx.channels = main.getArrayOfWritePointers();
    ctx.numChannels = main.getNumChannels();
    ctx.numSamples = buffer.getNumSamples();
    ctx.offline = isNonRealtime();
    if (auto* playHead = getPlayHead()) if (const auto now = playHead->getPosition()) {
        ctx.bpm = now->getBpm().orFallback(0.0);
        ctx.beat = now->getPpqPosition().orFallback(0.0);
        ctx.playing = now->getIsPlaying() && now->getPpqPosition().hasValue();
    }
    if (getBusCount(true) > 1 && getBus(true, 1)->isEnabled()) {
        auto sc = getBusBuffer(buffer, true, 1);
        ctx.sidechain = sc.getArrayOfReadPointers();
        ctx.numSidechainChannels = sc.getNumChannels();
    }
    module_->process(ctx);

    const int lat = module_->latencySamples();
    if (lat != getLatencySamples()) setLatencySamples(lat); // honest per-mode latency (§6)
}

void NightrigProcessor::getStateInformation(juce::MemoryBlock& dest) {
    const auto text = saveStateText();
    dest.replaceAll(text.data(), text.size());
}

void NightrigProcessor::setStateInformation(const void* data, int size) {
    if (loadStateText(std::string(static_cast<const char*>(data), static_cast<size_t>(size)))) discardHistory();
}

bool NightrigProcessor::loadStateText(const std::string& text) {
    auto scratch = createModule(module_->moduleId());
    const auto loaded = scratch->loadState(text);
    if (!loaded.ok) return false;
    juce::File ir;
    if (const auto it = loaded.meta.find("ir.path"); it != loaded.meta.end()) {
        const auto path = juce::String::fromUTF8(it->second.c_str());
        if (juce::File::isAbsolutePath(path)) ir = juce::File(path);
    }
    if (ir != irFile() || !irLoaded()) {
        // A missing file keeps its path, so the project recovers once the file is back.
        if (ir == juce::File() || !readIr(ir)) clearIr(ir);
    }
    for (size_t i = 0; i < params_.size(); ++i)
        params_[i]->setValueNotifyingHost(params_[i]->convertTo0to1(scratch->params().get(static_cast<int>(i))));
    return true;
}

std::string NightrigProcessor::saveStateText(StateMap meta) const {
    // The host parameters are the truth: without running audio the module has not seen them yet.
    for (size_t i = 0; i < params_.size(); ++i)
        module_->params().set(static_cast<int>(i), params_[i]->convertFrom0to1(params_[i]->getValue()));
    if (irFile() != juce::File()) meta["ir.path"] = irFile().getFullPathName().toStdString();
    return module_->saveState(meta);
}

juce::File NightrigProcessor::irFile() const { const juce::ScopedLock lock(irLock_); return irFile_; }

void NightrigProcessor::clearIr(const juce::File& keepPath) {
    if (auto* host = dynamic_cast<amp::UserIrHost*>(module_.get())) host->setUserIr({}, 0.0);
    const juce::ScopedLock lock(irLock_);
    irFile_ = keepPath;
    irLoaded_ = false;
}

bool NightrigProcessor::readIr(const juce::File& file) {
    auto* host = dynamic_cast<amp::UserIrHost*>(module_.get());
    if (host == nullptr || !file.existsAsFile()) return false;
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
    if (reader == nullptr || reader->lengthInSamples <= 0 || !(reader->sampleRate > 0.0)) return false;
    const int n = static_cast<int>(juce::jmin<juce::int64>(reader->lengthInSamples, static_cast<juce::int64>(reader->sampleRate)));
    juce::AudioBuffer<float> buffer(static_cast<int>(reader->numChannels), n);
    if (!reader->read(&buffer, 0, n, 0, true, true)) return false;
    const auto* d = buffer.getReadPointer(0); // a stereo IR contributes its left channel
    host->setUserIr(std::vector<float>(d, d + n), reader->sampleRate);
    const juce::ScopedLock lock(irLock_);
    irFile_ = file;
    irLoaded_ = true;
    return true;
}

bool NightrigProcessor::loadIrFile(const juce::File& file) { return readIr(file); }

// ---------------------------------------------------------------------------
// Undo history. JUCE's parameter attachments open transactions but record
// nothing themselves, so gestures are turned into actions here.
namespace {

class ParameterChange : public juce::UndoableAction {
public:
    ParameterChange(juce::RangedAudioParameter& p, float before, float after) : p_(p), before_(before), after_(after) {}
    bool perform() override { p_.setValueNotifyingHost(after_); return true; }
    bool undo() override { p_.setValueNotifyingHost(before_); return true; }
private:
    juce::RangedAudioParameter& p_;
    float before_, after_;
};

class StateChange : public juce::UndoableAction {
public:
    StateChange(NightrigProcessor& p, std::string before, std::string after) : p_(p), before_(std::move(before)), after_(std::move(after)) {}
    bool perform() override { return p_.loadStateText(after_); }
    bool undo() override { return p_.loadStateText(before_); }
private:
    NightrigProcessor& p_;
    std::string before_, after_;
};

} // namespace

void NightrigProcessor::dropStaleHistory() { if (historyStale_.exchange(false)) undo_.clearUndoHistory(); }

void NightrigProcessor::parameterGestureChanged(int index, bool starting) {
    if (!juce::MessageManager::existsAndIsCurrentThread() || index < 0 || index >= static_cast<int>(params_.size())) return;
    auto& param = *params_[static_cast<size_t>(index)];
    auto& start = gestureStart_[static_cast<size_t>(index)];
    if (starting) { start = param.getValue(); return; }
    dropStaleHistory();
    const float now = param.getValue();
    if (now < start || now > start) undo_.perform(new ParameterChange(param, start, now));
}

void NightrigProcessor::undo() { dropStaleHistory(); undo_.undo(); }
void NightrigProcessor::redo() { dropStaleHistory(); undo_.redo(); }

bool NightrigProcessor::loadStateUndoable(const std::string& text) {
    if (!createModule(module_->moduleId())->loadState(text).ok) return false;
    dropStaleHistory();
    undo_.beginNewTransaction();
    return undo_.perform(new StateChange(*this, saveStateText(), text));
}

bool NightrigProcessor::loadIrUndoable(const juce::File& file) {
    const auto before = saveStateText();
    if (!readIr(file)) return false;
    const auto* host = dynamic_cast<const amp::UserIrHost*>(module_.get());
    if (auto* cab = parameterFor("cab.type"); cab != nullptr && host != nullptr) cab->setValueNotifyingHost(cab->convertTo0to1(static_cast<float>(host->userCabChoice())));
    dropStaleHistory();
    undo_.beginNewTransaction();
    return undo_.perform(new StateChange(*this, before, saveStateText()));
}

juce::AudioProcessorEditor* NightrigProcessor::createEditor() {
    if (dynamic_cast<amp::NightrigAmp*>(module_.get()) != nullptr) return new AmpEditor(*this);
    if (dynamic_cast<bass::NightrigBass*>(module_.get()) != nullptr) return new BassEditor(*this);
    if (dynamic_cast<eq::NightrigEq*>(module_.get()) != nullptr) return new EqEditor(*this);
    if (dynamic_cast<keysfx::NightrigKeysFx*>(module_.get()) != nullptr) return new KeysEditor(*this);
    if (dynamic_cast<drumfx::NightrigDrumFx*>(module_.get()) != nullptr) return new DrumsEditor(*this);
    return new juce::GenericAudioProcessorEditor(*this);
}

} // namespace nightrig::juce_wrapper

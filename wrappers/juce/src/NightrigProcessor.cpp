#include "NightrigProcessor.h"
#include "AcousticEditor.h"
#include "AmpEditor.h"
#include "BassEditor.h"
#include "EqEditor.h"
#include "DrumsEditor.h"
#include "KeysEditor.h"
#include "VocalsEditor.h"
#include "nightrig/amp/NightrigAmp.h"
#include "nightrig/eq/NightrigEq.h"
#include "nightrig/modules/Registry.h"
#include <juce_audio_formats/juce_audio_formats.h>

#include <array>
#include <iomanip>
#include <locale>
#include <sstream>

namespace nightrig::juce_wrapper {

/** Background thread for non-real-time module work (kernel design, IR/sample loading). */
class NightrigProcessor::Worker : public juce::Thread {
public:
    explicit Worker(NightrigProcessor& p) : juce::Thread("Nightrig worker"), p_(p) {}
    ~Worker() override { stop(); }
    /** Waits as long as a running design takes. With a time limit JUCE would kill the thread
        in the middle of its work, with the memory and the lock it is using. */
    void stop() { stopThread(-1); }
    void run() override {
        while (!threadShouldExit()) {
            {
                const juce::ScopedLock lock(p_.workerLock_);
                // Offline renders update in processBlock instead, so that every bounce is identical.
                const double now = juce::Time::getMillisecondCounterHiRes();
                if (!p_.isNonRealtime() && now >= next_ && p_.module_->updateNonRealtime())
                    next_ = now + 1000.0 * p_.module_->updateIntervalSeconds();
            }
            wait(15);
        }
    }
private:
    NightrigProcessor& p_;
    double next_ = 0.0; // earliest time of the next update, ms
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
    startTimerHz(30); // latency reporting on the message thread (NR-03)
}

NightrigProcessor::~NightrigProcessor() {
    stopTimer();
    for (auto* p : params_) p->removeListener(this);
    worker_.reset();
}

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
    worker_->stop();
    pushHostParamsToModule();
    { const juce::ScopedLock lock(workerLock_); module_->prepare(sampleRate, juce::jmax(16, samplesPerBlock), juce::jmax(1, getMainBusNumOutputChannels())); }
    setLatencySamples(module_->latencySamples());
    worker_->startThread(juce::Thread::Priority::low);
}

void NightrigProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    // Host parameters -> lock-free module store (no allocation).
    pushHostParamsToModule();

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

// The settings remembered for the other instruments belong to the project, not to presets or undo steps.
static const std::string kMemoryKey = "memory.";

void NightrigProcessor::getStateInformation(juce::MemoryBlock& dest) {
    StateMap meta;
    {
        const juce::ScopedLock lock(memoryLock_);
        for (const auto& [type, settings] : memory_) {
            std::ostringstream os;
            os.imbue(std::locale::classic());
            os << std::setprecision(9);
            for (const auto& [id, v] : settings) os << id << ' ' << v << ' ';
            meta[kMemoryKey + std::to_string(type)] = os.str();
        }
    }
    const auto text = saveStateText(meta);
    dest.replaceAll(text.data(), text.size());
}

void NightrigProcessor::setStateInformation(const void* data, int size) {
    const std::string text(static_cast<const char*>(data), static_cast<size_t>(size));
    if (!loadStateText(text)) return;
    discardHistory();
    StateMap map; std::string error;
    state::parse(text, map, error);
    const std::string prefix = "meta." + kMemoryKey;
    const juce::ScopedLock lock(memoryLock_);
    memory_.clear();
    for (const auto& [key, value] : map) {
        if (key.rfind(prefix, 0) != 0) continue;
        std::istringstream is(value);
        is.imbue(std::locale::classic());
        auto& settings = memory_[juce::String(key.substr(prefix.size())).getIntValue()];
        std::string id; float v = 0.0f;
        while (is >> id >> v) settings.emplace_back(id, v);
    }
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
    pushHostParamsToModule(); // module store matches at once, not only after the next block (NR-04)
    return true;
}

std::string NightrigProcessor::saveStateText(StateMap meta) const {
    // The host parameters are the truth: without running audio the module has not seen them yet (NR-04).
    pushHostParamsToModule();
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
    using Host = amp::UserIrHost;
    // The header decides how much memory is needed, so it is checked first: a damaged file can claim anything.
    if (reader == nullptr || reader->lengthInSamples <= 0 || !(reader->sampleRate >= Host::kMinIrRate && reader->sampleRate <= Host::kMaxIrRate)
        || reader->numChannels < 1 || reader->numChannels > static_cast<unsigned int>(Host::kMaxIrChannels)) return false;
    const int n = static_cast<int>(juce::jmin<juce::int64>(reader->lengthInSamples, static_cast<juce::int64>(Host::kMaxIrSeconds * reader->sampleRate)));
    const int channels = static_cast<int>(reader->numChannels);
    juce::AudioBuffer<float> buffer(channels, n);
    if (!reader->read(buffer.getArrayOfWritePointers(), channels, 0, n)) return false;
    const auto* d = buffer.getReadPointer(Host::loudestChannel(buffer.getArrayOfReadPointers(), channels, n));
    if (!host->setUserIr(std::vector<float>(d, d + n), reader->sampleRate)) return false;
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

void NightrigProcessor::switchType(int from, const Settings& fromStarter, int to, const Settings& toStarter) {
    Settings target = toStarter;
    {
        const juce::ScopedLock lock(memoryLock_);
        auto& leaving = memory_[from];
        leaving = fromStarter;
        for (auto& [id, v] : leaving) { auto* q = parameterFor(id); v = q->convertFrom0to1(q->getValue()); }
        if (const auto known = memory_.find(to); known != memory_.end())
            for (auto& [id, v] : target) for (const auto& [storedId, stored] : known->second) if (storedId == id && std::isfinite(stored)) v = stored;
    }
    undo_.beginNewTransaction(); // everything below undoes as one step
    for (const auto& [id, v] : target) {
        auto* q = parameterFor(id);
        q->beginChangeGesture();
        q->setValueNotifyingHost(q->convertTo0to1(v));
        q->endChangeGesture();
    }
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
    if (dynamic_cast<vocalfx::NightrigVocalFx*>(module_.get()) != nullptr) return new VocalsEditor(*this);
    if (dynamic_cast<acousticfx::NightrigAcousticFx*>(module_.get()) != nullptr) return new AcousticEditor(*this);
    return new juce::GenericAudioProcessorEditor(*this);
}

} // namespace nightrig::juce_wrapper

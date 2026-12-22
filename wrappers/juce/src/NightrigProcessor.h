// Thin JUCE wrapper around any nightrig::Module (VST3 / AU / AAX / CLAP / Standalone).
// No DSP lives here (CLAUDE.md §6): it only maps buses, parameters, state and latency.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "nightrig/core/Module.h"
#include <atomic>
#include <map>
#include <string>
#include <memory>
#include <vector>

namespace nightrig::juce_wrapper {

class NightrigProcessor : public juce::AudioProcessor,
                          private juce::AudioProcessorParameter::Listener,
                          private juce::Timer {
public:
    explicit NightrigProcessor(const std::string& moduleId);
    ~NightrigProcessor() override;

    // AudioProcessor
    const juce::String getName() const override { return module_->displayName(); }
    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override { module_->reset(); }
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    /** The host's own bypass button drives the latency-compensated bypass of the module. */
    juce::AudioProcessorParameter* getBypassParameter() const override { return parameterFor("bypass"); }
    bool hasEditor() const override { return true; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return module_->tailSeconds(); }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    Module& module() noexcept { return *module_; }
    juce::RangedAudioParameter* parameterFor(int moduleIndex) const { return params_[static_cast<size_t>(moduleIndex)]; }
    juce::RangedAudioParameter* parameterFor(const std::string& id) const;

    /** Load a NIGHTRIG-STATE text (preset) and push it to host parameters. */
    bool loadStateText(const std::string& text);
    /** Snapshot of the current host parameters (also valid while audio is stopped, NR-04). */
    std::string saveStateText(StateMap meta = {}) const;

    /** Read a cabinet impulse response from disk (message thread). The path is
        saved with the state; the audio itself stays in the user's file. */
    bool loadIrFile(const juce::File& file);   // on failure the current IR stays
    juce::File irFile() const;
    bool irLoaded() const { return irLoaded_.load(); }

    // In-plugin undo history (CLAUDE.md §5).
    // Every completed parameter gesture is recorded; host automation is not.
    juce::UndoManager& undoManager() noexcept { return undo_; }
    void undo();
    void redo();
    /** Load a whole state (preset) as one undoable step. */
    bool loadStateUndoable(const std::string& text);
    /** Load an IR and select it, as one undoable step. */
    bool loadIrUndoable(const juce::File& file);
    /** Forget the history, e.g. after the host restored a project. Any thread. */
    void discardHistory() noexcept { historyStale_ = true; }

private:
    explicit NightrigProcessor(std::unique_ptr<Module> m);
    class Worker;
    void parameterValueChanged(int, float) override {}
    void parameterGestureChanged(int index, bool starting) override;
    bool readIr(const juce::File& file);
    void clearIr(const juce::File& keepPath);
    void dropStaleHistory();
    static juce::AudioProcessor::BusesProperties makeBuses(const Module& m);
    /** Copy host parameter values into the module's lock-free store (RT-safe, any thread). */
    void pushHostParamsToModule() const noexcept;
    /** Message thread: report the module's latency to the host (NR-03, never from processBlock). */
    void timerCallback() override;

    std::unique_ptr<Module> module_;
    std::vector<juce::RangedAudioParameter*> params_;   // index-aligned with module params
    std::vector<float> gestureStart_;
    std::atomic<bool> historyStale_{ false };
    juce::CriticalSection workerLock_;      // worker vs. offline render; never taken in real time
    std::unique_ptr<Worker> worker_;
    juce::UndoManager undo_;
    juce::CriticalSection irLock_;          // never taken on the audio thread
    juce::File irFile_;
    std::atomic<bool> irLoaded_{ false };
};

} // namespace nightrig::juce_wrapper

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

class NightrigProcessor : public juce::AudioProcessor, private juce::Timer {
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
    std::string saveStateText(const StateMap& meta = {}) const {
        pushHostParamsToModule();
        return module_->saveState(meta);
    }

    // In-plugin undo history (CLAUDE.md §5).
    juce::UndoManager& undoManager() noexcept { return undo_; }

private:
    explicit NightrigProcessor(std::unique_ptr<Module> m);
    class Worker;
    static juce::AudioProcessor::BusesProperties makeBuses(const Module& m);
    /** Copy host parameter values into the module's lock-free store (RT-safe, any thread). */
    void pushHostParamsToModule() const noexcept;
    /** Message thread: report the module's latency to the host (NR-03, never from processBlock). */
    void timerCallback() override;

    std::unique_ptr<Module> module_;
    std::vector<juce::RangedAudioParameter*> params_;   // index-aligned with module params
    std::vector<std::atomic<float>*> raw_;
    std::unique_ptr<Worker> worker_;
    juce::UndoManager undo_;
};

} // namespace nightrig::juce_wrapper

// Thin JUCE wrapper around any nightrig::Module (VST3 / AU / AAX / CLAP / Standalone).
// No DSP lives here (CLAUDE.md §6): it only maps buses, parameters, state and latency.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "nightrig/core/Module.h"
#include <atomic>
#include <memory>
#include <vector>

namespace nightrig::juce_wrapper {

class NightrigProcessor : public juce::AudioProcessor {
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
    std::string saveStateText(StateMap meta = {}) const;

    /** Read a cabinet impulse response from disk (message thread). The path is
        saved with the state; the audio itself stays in the user's file. */
    bool loadIrFile(const juce::File& file);
    juce::File irFile() const;
    bool irLoaded() const { return irLoaded_.load(); }

    // In-plugin undo history (CLAUDE.md §5).
    juce::UndoManager& undoManager() noexcept { return undo_; }

private:
    explicit NightrigProcessor(std::unique_ptr<Module> m);
    class Worker;
    static juce::AudioProcessor::BusesProperties makeBuses(const Module& m);

    std::unique_ptr<Module> module_;
    std::vector<juce::RangedAudioParameter*> params_;   // index-aligned with module params
    std::vector<std::atomic<float>*> raw_;
    std::unique_ptr<Worker> worker_;
    juce::UndoManager undo_;
    juce::CriticalSection irLock_;          // never taken on the audio thread
    juce::File irFile_;
    std::atomic<bool> irLoaded_{ false };
};

} // namespace nightrig::juce_wrapper

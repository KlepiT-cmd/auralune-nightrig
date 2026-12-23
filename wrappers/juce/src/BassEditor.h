#pragma once
#include "EditorParts.h"
#include "nightrig/bass/NightrigBass.h"
#include <array>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace nightrig::juce_wrapper {

/** Nightrig Bass editor. Laid out once at base size and scaled as a whole. */
class BassEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit BassEditor(NightrigProcessor&);
    ~BassEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;

    static constexpr int kWidth = 1040, kHeight = 906;

private:
    struct Content : juce::Component {
        explicit Content(BassEditor& e) : owner(e) {}
        void paint(juce::Graphics& g) override { owner.paintContent(g); }
        BassEditor& owner;
    };
    void paintContent(juce::Graphics&);
    void layoutContent();
    void timerCallback() override;
    void selectHead(int head);
    void showHead(int head);         // refresh labels and visible knobs
    int currentHead() const;
    float valueOf(const std::string& id) const;
    void setParameter(const char* id, float value);
    void fillSounds();
    void loadSound(int index);
    void loadIr();
    HeadLook lookOf(int head) const;

    NightrigProcessor& proc_;
    bass::NightrigBass& bass_;
    ui::NightrigLookAndFeel lnf_;
    Content content_{ *this };
    EditorHeader header_;
    std::array<std::unique_ptr<HeadCard>, bass::kNumHeads> cards_;
    std::array<std::unique_ptr<CaptionedKnob>, amp::kNumKnobs> knobs_;
    std::array<juce::TextButton, amp::kMaxModes> modes_;
    std::unique_ptr<CaptionedKnob> inGain_, gate_, sag_, bias_, micPos_, micDist_, room_, diMix_, lows_, outGain_;
    std::vector<std::unique_ptr<PedalPanel>> pedals_; // in signal order; the first kFront sit before the amp
    juce::ComboBox source_, cab_, mic_, sounds_;
    juce::ToggleButton bright_, deep_, cabOn_, contrast_;
    juce::TextButton loadIr_{ "Load IR..." };
    juce::Label irName_, latency_, note_;
    LevelMeter inMeter_{ lnf_ }, outMeter_{ lnf_ };
    std::vector<std::unique_ptr<juce::ButtonParameterAttachment>> buttonAtts_;
    std::vector<std::unique_ptr<juce::ComboBoxParameterAttachment>> comboAtts_;
    struct Sound { std::string name, text; int head; };
    std::vector<Sound> soundList_;       // built-in presets, grouped by head

    /** Each amplifier keeps its own panel while the editor is open. */
    struct PanelMemory { std::array<float, amp::kNumKnobs> knobs{}; bool bright = false, deep = false; int mode = 0; };
    std::array<std::optional<PanelMemory>, bass::kNumHeads> panels_;
    int shownHead_ = -1, shownMode_ = -1;
    float drive_ = 0.0f;                 // glow, follows the input level
    std::unique_ptr<juce::FileChooser> chooser_;
};

} // namespace nightrig::juce_wrapper

#pragma once
#include "EditorParts.h"
#include "nightrig/vocalfx/NightrigVocalFx.h"
#include <array>
#include <map>

namespace nightrig::juce_wrapper {

/** The last seconds of the melody: what was sung (thin) and what comes out of Tune (bright), over the notes of the scale. */
class PitchView : public juce::Component, public juce::SettableTooltipClient {
public:
    explicit PitchView(ui::NightrigLookAndFeel& lnf) : lnf_(lnf) { setInterceptsMouseClicks(false, false); setTitle("Pitch"); }
    /** Notes as MIDI numbers, 0 = none. */
    void push(float sung, float tuned);
    void show(int key, int scale, bool tuning, juce::Colour accent);
    void paint(juce::Graphics&) override;
private:
    static constexpr int kPoints = 120;      // four seconds
    ui::NightrigLookAndFeel& lnf_;
    std::array<float, kPoints> sung_{}, tuned_{};
    int write_ = 0, key_ = 0, scale_ = 0;
    float centre_ = 57.0f;
    bool tuning_ = false;
    juce::Colour accent_;
};

/** One kind of voice in the rail: its microphone, the name and what it starts with. */
class VoiceCard : public juce::Button {
public:
    VoiceCard(int voice, ui::NightrigLookAndFeel& lnf);
    void paintButton(juce::Graphics&, bool highlighted, bool down) override;
private:
    int voice_;
    ui::NightrigLookAndFeel& lnf_;
};

/** Nightrig Vocal FX editor. Laid out once at base size and scaled as a whole. */
class VocalsEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit VocalsEditor(NightrigProcessor&);
    ~VocalsEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;

    static constexpr int kWidth = 1180, kHeight = 880;

private:
    struct Content : juce::Component {
        explicit Content(VocalsEditor& e) : owner(e) {}
        void paint(juce::Graphics& g) override { owner.paintContent(g); }
        VocalsEditor& owner;
    };
    void paintContent(juce::Graphics&);
    void paintStage(juce::Graphics&, juce::Rectangle<float>);
    void layoutContent();
    void timerCallback() override;
    void selectVoice(int voice);
    void showVoice(int voice);
    void fillSounds();
    void loadSound(int index);
    float valueOf(const std::string& id) const;
    int currentVoice() const;

    NightrigProcessor& proc_;
    vocalfx::NightrigVocalFx& vocals_;
    ui::NightrigLookAndFeel lnf_;
    Content content_{ *this };
    EditorHeader header_;
    std::array<std::unique_ptr<VoiceCard>, vocalfx::kNumVoices> cards_;
    std::array<std::unique_ptr<CaptionedKnob>, vocalfx::kNumVoiceKnobs> tone_;
    std::unique_ptr<CaptionedKnob> inGain_, outGain_;
    juce::ComboBox key_, scale_;
    juce::Label keyCaption_, scaleCaption_;
    std::unique_ptr<juce::ComboBoxParameterAttachment> keyAtt_, scaleAtt_;
    std::vector<std::unique_ptr<PedalPanel>> effects_; // in signal order
    PitchView pitch_{ lnf_ };
    LevelMeter inMeter_{ lnf_ }, outMeter_{ lnf_ };
    juce::ComboBox sounds_;              // built-in presets, grouped by voice
    struct Sound { std::string name, text; int voice; };
    std::vector<Sound> soundList_;
    juce::ToggleButton contrast_;
    juce::Label latency_, activity_;     // activity: what de-esser and compressor are doing

    /** Each voice keeps its own settings while the editor is open. */
    std::map<int, std::vector<std::pair<std::string, float>>> memory_;
    int shown_ = -1;
};

} // namespace nightrig::juce_wrapper

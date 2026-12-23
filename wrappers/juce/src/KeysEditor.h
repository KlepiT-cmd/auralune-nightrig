#pragma once
#include "EditorParts.h"
#include "nightrig/keysfx/NightrigKeysFx.h"
#include <array>
#include <map>

namespace nightrig::juce_wrapper {

/** One keyboard in the rail: a small drawing of its keys, its name and what it starts with. */
class KeyboardCard : public juce::Button {
public:
    KeyboardCard(int keyboard, ui::NightrigLookAndFeel& lnf);
    void paintButton(juce::Graphics&, bool highlighted, bool down) override;
private:
    int keyboard_;
    ui::NightrigLookAndFeel& lnf_;
};

/** Horn and drum seen from above, turning as the module turns them. */
class RotorView : public juce::Component {
public:
    explicit RotorView(ui::NightrigLookAndFeel& lnf) : lnf_(lnf) { setInterceptsMouseClicks(false, false); }
    void show(float horn, float drum, bool on);
    void paint(juce::Graphics&) override;
private:
    ui::NightrigLookAndFeel& lnf_;
    float horn_ = -1.0f, drum_ = 0.0f;
    bool on_ = false;
};

/** Nightrig Keys FX editor. Laid out once at base size and scaled as a whole. */
class KeysEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit KeysEditor(NightrigProcessor&);
    ~KeysEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;

    static constexpr int kWidth = 1040, kHeight = 860;

private:
    struct Content : juce::Component {
        explicit Content(KeysEditor& e) : owner(e) {}
        void paint(juce::Graphics& g) override { owner.paintContent(g); }
        KeysEditor& owner;
    };
    void paintContent(juce::Graphics&);
    void paintStage(juce::Graphics&, juce::Rectangle<float>);
    void layoutContent();
    void timerCallback() override;
    void selectKeyboard(int keyboard);
    void showKeyboard(int keyboard);     // refresh labels and visible knobs
    void fillSounds();
    void loadSound(int index);
    float valueOf(const std::string& id) const;
    int currentKeyboard() const;

    NightrigProcessor& proc_;
    keysfx::NightrigKeysFx& keys_;
    ui::NightrigLookAndFeel lnf_;
    Content content_{ *this };
    EditorHeader header_;
    std::array<std::unique_ptr<KeyboardCard>, keysfx::kNumKeyboards> cards_;
    std::array<std::unique_ptr<CaptionedKnob>, keysfx::kNumVoiceKnobs> voice_;
    std::unique_ptr<CaptionedKnob> inGain_, outGain_;
    std::vector<std::unique_ptr<PedalPanel>> effects_; // in signal order
    RotorView rotor_{ lnf_ };
    LevelMeter inMeter_{ lnf_ }, outMeter_{ lnf_ };
    juce::ComboBox sounds_;              // built-in presets, grouped by keyboard
    struct Sound { std::string name, text; int keyboard; };
    std::vector<Sound> soundList_;
    juce::ToggleButton contrast_;
    juce::Label latency_;

    /** Each keyboard keeps its own settings while the editor is open. */
    std::map<int, std::vector<std::pair<std::string, float>>> memory_;
    int shown_ = -1;
    float glow_ = 0.0f;                  // keys light up with the input level
};

} // namespace nightrig::juce_wrapper

#pragma once
#include "EditorParts.h"
#include "nightrig/acousticfx/NightrigAcousticFx.h"
#include <array>
#include <map>

namespace nightrig::juce_wrapper {

/** A line drawing of the chosen instrument. Its glow follows the playing. */
class InstrumentView : public juce::Component {
public:
    explicit InstrumentView(ui::NightrigLookAndFeel& lnf) : lnf_(lnf) { setInterceptsMouseClicks(false, false); }
    void show(int instrument, float glow);
    void paint(juce::Graphics&) override;
    static void draw(juce::Graphics& g, juce::Rectangle<float> r, int instrument, juce::Colour colour, float glow);
private:
    ui::NightrigLookAndFeel& lnf_;
    int instrument_ = 0;
    float glow_ = 0.0f;
};

/** One instrument in the rail. */
class InstrumentCard : public juce::Button {
public:
    InstrumentCard(int instrument, ui::NightrigLookAndFeel& lnf);
    void paintButton(juce::Graphics&, bool highlighted, bool down) override;
private:
    int instrument_;
    ui::NightrigLookAndFeel& lnf_;
};

/** Nightrig Acoustic FX editor. Laid out once at base size and scaled as a whole. */
class AcousticEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit AcousticEditor(NightrigProcessor&);
    ~AcousticEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;

    static constexpr int kWidth = 1040, kHeight = 860;

private:
    struct Content : juce::Component {
        explicit Content(AcousticEditor& e) : owner(e) {}
        void paint(juce::Graphics& g) override { owner.paintContent(g); }
        AcousticEditor& owner;
    };
    void paintContent(juce::Graphics&);
    void paintStage(juce::Graphics&, juce::Rectangle<float>);
    void layoutContent();
    void timerCallback() override;
    void selectInstrument(int instrument);
    void showInstrument(int instrument);
    void fillSounds();
    void loadSound(int index);
    float valueOf(const std::string& id) const;
    int currentInstrument() const;

    NightrigProcessor& proc_;
    acousticfx::NightrigAcousticFx& fx_;
    ui::NightrigLookAndFeel lnf_;
    Content content_{ *this };
    EditorHeader header_;
    std::array<std::unique_ptr<InstrumentCard>, acousticfx::kNumInstruments> cards_;
    std::array<std::unique_ptr<CaptionedKnob>, acousticfx::kNumVoiceKnobs> voice_;
    std::unique_ptr<CaptionedKnob> inGain_, outGain_;
    std::vector<std::unique_ptr<PedalPanel>> effects_; // in signal order
    InstrumentView view_{ lnf_ };
    LevelMeter inMeter_{ lnf_ }, outMeter_{ lnf_ };
    juce::ComboBox sounds_;              // built-in presets, grouped by instrument
    struct Sound { std::string name, text; int instrument; };
    std::vector<Sound> soundList_;
    juce::ToggleButton contrast_;
    juce::Label latency_, activity_;     // activity: what Tame and the mute are doing

    /** Each instrument keeps its own settings while the editor is open. */
    std::map<int, std::vector<std::pair<std::string, float>>> memory_;
    int shown_ = -1;
    float glow_ = 0.0f;                  // input level
};

} // namespace nightrig::juce_wrapper

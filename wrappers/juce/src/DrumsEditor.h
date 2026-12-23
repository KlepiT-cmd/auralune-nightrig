#pragma once
#include "EditorParts.h"
#include "nightrig/drumfx/NightrigDrumFx.h"
#include <array>
#include <map>

namespace nightrig::juce_wrapper {

/** A drum kit seen from above. The chosen drums are lit; the light follows the playing. */
class KitView : public juce::Component {
public:
    explicit KitView(ui::NightrigLookAndFeel& lnf) : lnf_(lnf) { setInterceptsMouseClicks(false, false); }
    void show(int drum, float glow, float flash);
    void paint(juce::Graphics&) override;
    static void draw(juce::Graphics& g, juce::Rectangle<float> r, int drum, juce::Colour lit, juce::Colour dim, float glow);
private:
    ui::NightrigLookAndFeel& lnf_;
    int drum_ = 0;
    float glow_ = 0.0f, flash_ = 0.0f;
};

/** One kind of drum in the rail: a small kit with its drums lit, the name and what it starts with. */
class DrumCard : public juce::Button {
public:
    DrumCard(int drum, ui::NightrigLookAndFeel& lnf);
    void paintButton(juce::Graphics&, bool highlighted, bool down) override;
private:
    int drum_;
    ui::NightrigLookAndFeel& lnf_;
};

/** Nightrig Drum FX editor. Laid out once at base size and scaled as a whole. */
class DrumsEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit DrumsEditor(NightrigProcessor&);
    ~DrumsEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;

    static constexpr int kWidth = 1040, kHeight = 860;

private:
    struct Content : juce::Component {
        explicit Content(DrumsEditor& e) : owner(e) {}
        void paint(juce::Graphics& g) override { owner.paintContent(g); }
        DrumsEditor& owner;
    };
    void paintContent(juce::Graphics&);
    void paintStage(juce::Graphics&, juce::Rectangle<float>);
    void layoutContent();
    void timerCallback() override;
    void selectDrum(int drum);
    void showDrum(int drum);
    void fillSounds();
    void loadSound(int index);
    float valueOf(const std::string& id) const;
    int currentDrum() const;

    NightrigProcessor& proc_;
    drumfx::NightrigDrumFx& drums_;
    ui::NightrigLookAndFeel lnf_;
    Content content_{ *this };
    EditorHeader header_;
    std::array<std::unique_ptr<DrumCard>, drumfx::kNumDrums> cards_;
    std::array<std::unique_ptr<CaptionedKnob>, drumfx::kNumVoiceKnobs> voice_;
    std::unique_ptr<CaptionedKnob> inGain_, outGain_;
    std::vector<std::unique_ptr<PedalPanel>> effects_; // in signal order
    KitView kit_{ lnf_ };
    LevelMeter inMeter_{ lnf_ }, outMeter_{ lnf_ };
    juce::ComboBox sounds_;              // built-in presets, grouped by drum
    struct Sound { std::string name, text; int drum; };
    std::vector<Sound> soundList_;
    juce::ToggleButton contrast_;
    juce::Label latency_, activity_;     // activity: what gate and compressor are doing

    /** Each drum keeps its own settings while the editor is open. */
    std::map<int, std::vector<std::pair<std::string, float>>> memory_;
    int shown_ = -1, hits_ = 0;
    float glow_ = 0.0f, flash_ = 0.0f;   // input level and layer hits
};

} // namespace nightrig::juce_wrapper

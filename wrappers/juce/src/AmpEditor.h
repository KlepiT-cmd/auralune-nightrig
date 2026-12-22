#pragma once
#include "NightrigProcessor.h"
#include "../../../ui/juce/GestureSlider.h"
#include "../../../ui/juce/NightrigLookAndFeel.h"
#include "nightrig/amp/NightrigAmp.h"
#include <array>
#include <functional>
#include <memory>
#include <optional>

namespace nightrig::juce_wrapper {

/** One selectable amplifier in the rail: make, model and generic archetype. */
class HeadCard : public juce::Button {
public:
    HeadCard(int head, ui::NightrigLookAndFeel& lnf);
    void paintButton(juce::Graphics&, bool highlighted, bool down) override;
private:
    int head_;
    ui::NightrigLookAndFeel& lnf_;
};

/** A captioned rotary knob bound to one parameter. */
class CaptionedKnob : public juce::Component {
public:
    CaptionedKnob(NightrigProcessor& p, const std::string& id, const juce::String& caption);
    void setCaption(const juce::String& text);
    void setAccessibleName(const juce::String& text) { slider_.setTitle(text); }
    void resized() override;
private:
    juce::Label caption_;
    ui::GestureSlider slider_;
    std::unique_ptr<juce::SliderParameterAttachment> attachment_;
};

/** One pedal on the board: footswitch, optional type selector and its knobs. */
class PedalPanel : public juce::Component {
public:
    struct Knob { const char* id; const char* caption; };
    PedalPanel(NightrigProcessor& p, ui::NightrigLookAndFeel& lnf, const juce::String& name, const char* onId, const char* typeId,
               std::initializer_list<Knob> knobs, juce::Colour accent);
    void paint(juce::Graphics&) override;
    void resized() override;
    int numKnobs() const { return static_cast<int>(knobs_.size()); }
private:
    ui::NightrigLookAndFeel& lnf_;
    juce::Colour accent_;
    juce::ToggleButton on_;
    juce::ComboBox type_;
    std::vector<std::unique_ptr<CaptionedKnob>> knobs_;
    std::unique_ptr<juce::ButtonParameterAttachment> onAtt_;
    std::unique_ptr<juce::ComboBoxParameterAttachment> typeAtt_;
};

class LevelMeter : public juce::Component {
public:
    explicit LevelMeter(ui::NightrigLookAndFeel& lnf) : lnf_(lnf) {}
    void push(float peak);
    void paint(juce::Graphics&) override;
private:
    ui::NightrigLookAndFeel& lnf_;
    float levelDb_ = -90.0f, holdDb_ = -90.0f;
    int holdTicks_ = 0;
};

/** Nightrig Amp editor. Laid out once at base size and scaled as a whole. */
class AmpEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit AmpEditor(NightrigProcessor&);
    ~AmpEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;

    static constexpr int kWidth = 1040, kHeight = 804;

private:
    struct Content : juce::Component {
        explicit Content(AmpEditor& e) : owner(e) {}
        void paint(juce::Graphics& g) override { owner.paintContent(g); }
        AmpEditor& owner;
    };
    void paintContent(juce::Graphics&);
    void paintHead(juce::Graphics&, juce::Rectangle<float>);
    void paintPanel(juce::Graphics&, juce::Rectangle<int>, const juce::String& title);
    void layoutContent();
    void timerCallback() override;
    void selectHead(int head);
    void showHead(int head);         // refresh labels and visible knobs
    int currentHead() const;
    void setParameter(const char* id, float value);
    void toggleAB();
    void savePreset();
    void loadPreset();
    void loadIr();
    void addCombo(juce::ComboBox&, const char* id);
    void addToggle(juce::ToggleButton&, const char* id, const juce::String& text);

    NightrigProcessor& proc_;
    amp::NightrigAmp& amp_;
    ui::NightrigLookAndFeel lnf_;
    juce::Image logo_;
    Content content_{ *this };

    std::array<std::unique_ptr<HeadCard>, amp::kNumHeads> cards_;
    std::array<std::unique_ptr<CaptionedKnob>, amp::kNumKnobs> knobs_;
    std::array<juce::TextButton, amp::kMaxModes> modes_;
    std::unique_ptr<CaptionedKnob> inGain_, gate_, sag_, bias_, micPos_, micDist_, room_, outGain_;
    std::vector<std::unique_ptr<PedalPanel>> pedals_; // in signal order; the first three sit before the amp
    juce::ComboBox source_, quality_, cab_, mic_, scale_;
    juce::ToggleButton bright_, cabOn_, bypass_, delta_, match_, contrast_;
    juce::TextButton ab_{ "A" }, undo_{ "Undo" }, redo_{ "Redo" }, save_{ "Save" }, load_{ "Load" }, loadIr_{ "Load IR..." };
    juce::Label irName_, latency_;
    LevelMeter inMeter_{ lnf_ }, outMeter_{ lnf_ };
    std::vector<std::unique_ptr<juce::ButtonParameterAttachment>> buttonAtts_;
    std::vector<std::unique_ptr<juce::ComboBoxParameterAttachment>> comboAtts_;

    /** Each amplifier keeps its own panel while the editor is open. */
    struct PanelMemory { std::array<float, amp::kNumKnobs> knobs{}; bool bright = false; int mode = 0; };
    std::array<std::optional<PanelMemory>, amp::kNumHeads> panels_;
    int shownHead_ = -1, shownMode_ = -1;
    float drive_ = 0.0f;             // tube glow, follows the input level
    std::string stateA_, stateB_;
    bool onB_ = false;
    std::unique_ptr<juce::FileChooser> chooser_;
};

} // namespace nightrig::juce_wrapper

// Building blocks shared by the instrument editors (Nightrig Amp, Nightrig Keys FX).
#pragma once
#include "NightrigProcessor.h"
#include "../../../ui/juce/GestureSlider.h"
#include "../../../ui/juce/NightrigLookAndFeel.h"
#include <functional>
#include <initializer_list>
#include <memory>
#include <vector>

namespace nightrig::juce_wrapper {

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

/** How one amplifier introduces itself: names as plain text and Nightrig's own tint. */
struct HeadLook { const char* make; const char* model; const char* archetype; juce::Colour tint; };

/** One selectable amplifier in the rail: make, model and generic archetype. */
class HeadCard : public juce::Button {
public:
    HeadCard(const HeadLook& look, ui::NightrigLookAndFeel& lnf);
    void paintButton(juce::Graphics&, bool highlighted, bool down) override;
private:
    HeadLook look_;
    ui::NightrigLookAndFeel& lnf_;
};

/** The chosen amplifier, drawn large in Nightrig's own style. drive 0..1 lights the tubes or lamps. */
void paintAmpHead(juce::Graphics&, ui::NightrigLookAndFeel&, juce::Rectangle<float>, const HeadLook&, float drive, float grilleHeight = 118.0f, bool tubes = true);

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

/** Title, quality, bypass, delta, match, A/B, undo, presets and UI scale: the top row of an editor. */
class EditorHeader : public juce::Component {
public:
    EditorHeader(NightrigProcessor& p, ui::NightrigLookAndFeel& lnf, const juce::String& product);
    std::function<void(float)> onScale;      // 0.75 .. 2
    void toggleBypass() { bypass_.triggerClick(); }
    void paint(juce::Graphics&) override;
    void resized() override;
private:
    void toggleAB();
    void savePreset();
    void loadPreset();
    NightrigProcessor& proc_;
    ui::NightrigLookAndFeel& lnf_;
    juce::String product_;
    juce::Image logo_;
    juce::ComboBox quality_, scale_;
    juce::ToggleButton bypass_, delta_, match_;
    juce::TextButton ab_{ "A" }, undo_{ "Undo" }, redo_{ "Redo" }, save_{ "Save" }, load_{ "Load" };
    std::unique_ptr<juce::ComboBoxParameterAttachment> qualityAtt_;
    std::vector<std::unique_ptr<juce::ButtonParameterAttachment>> buttonAtts_;
    std::string stateA_, stateB_;
    bool onB_ = false;
    std::unique_ptr<juce::FileChooser> chooser_;
};

} // namespace nightrig::juce_wrapper

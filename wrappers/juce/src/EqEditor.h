#pragma once
#include "NightrigProcessor.h"
#include "../../../ui/juce/GestureSlider.h"
#include "../../../ui/juce/NightrigLookAndFeel.h"
#include "nightrig/eq/NightrigEq.h"
#include <array>
#include <memory>

namespace nightrig::juce_wrapper {

/** Response curve + spectrum + per-band dynamic activity. Draggable band nodes. */
class ResponseView : public juce::Component, private juce::Timer {
public:
    ResponseView(NightrigProcessor& p, eq::NightrigEq& eq, ui::NightrigLookAndFeel& lnf);
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
private:
    void timerCallback() override;
    float xForFreq(double f) const;
    double freqForX(float x) const;
    float yForDb(double db) const;
    double dbForY(float y) const;
    int hitBand(juce::Point<float> pt) const;

    NightrigProcessor& proc_;
    eq::NightrigEq& eq_;
    ui::NightrigLookAndFeel& lnf_;
    std::vector<float> spectrum_;
    int dragging_ = -1;
    static constexpr double kRangeDb = 24.0;
};

/** One band column: on, type, freq, gain, Q, placement, dynamic. */
class BandStrip : public juce::Component {
public:
    BandStrip(NightrigProcessor& p, int band);
    void resized() override;
    void paint(juce::Graphics&) override;
private:
    int band_;
    juce::ToggleButton on_, dyn_;
    juce::ComboBox type_, place_;
    ui::GestureSlider freq_, gain_, q_, thr_, range_;
    juce::Label caption_;
    std::vector<std::unique_ptr<juce::SliderParameterAttachment>> sliders_;
    std::unique_ptr<juce::ButtonParameterAttachment> onAtt_, dynAtt_;
    std::unique_ptr<juce::ComboBoxParameterAttachment> typeAtt_, placeAtt_;
};

class EqEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit EqEditor(NightrigProcessor&);
    ~EqEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;
private:
    void timerCallback() override;
    void toggleAB();
    void savePreset();
    void loadPreset();

    NightrigProcessor& proc_;
    eq::NightrigEq& eq_;
    ui::NightrigLookAndFeel lnf_;
    juce::Image logo_;
    ResponseView response_;
    std::array<std::unique_ptr<BandStrip>, eq::kNumBands> strips_;
    juce::ComboBox phase_, quality_, scale_;
    ui::GestureSlider outGain_;
    juce::ToggleButton bypass_, delta_, match_, contrast_;
    juce::TextButton ab_{ "A" }, undo_{ "Undo" }, redo_{ "Redo" }, save_{ "Save" }, load_{ "Load" };
    juce::Label latency_, matchInfo_;
    std::vector<std::unique_ptr<juce::SliderParameterAttachment>> sliderAtts_;
    std::vector<std::unique_ptr<juce::ButtonParameterAttachment>> buttonAtts_;
    std::vector<std::unique_ptr<juce::ComboBoxParameterAttachment>> comboAtts_;
    std::string stateA_, stateB_;
    bool onB_ = false;
    std::unique_ptr<juce::FileChooser> chooser_;
};

} // namespace nightrig::juce_wrapper

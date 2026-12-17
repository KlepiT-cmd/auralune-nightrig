#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "nightrig/ui/Theme.h"

namespace nightrig::ui {

/** Shared JUCE look-and-feel for every Nightrig editor. */
class NightrigLookAndFeel : public juce::LookAndFeel_V4 {
public:
    NightrigLookAndFeel();
    void setHighContrast(bool hc);
    bool isHighContrast() const noexcept { return highContrast_; }
    const Palette& palette() const noexcept { return highContrast_ ? kHighContrast : kDark; }
    static juce::Colour c(uint32_t argb) { return juce::Colour(argb); }

    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawToggleButton(juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;

private:
    void applyColours();
    bool highContrast_ = false;
};

} // namespace nightrig::ui

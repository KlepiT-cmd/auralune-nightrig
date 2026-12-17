#include "NightrigLookAndFeel.h"

namespace nightrig::ui {

NightrigLookAndFeel::NightrigLookAndFeel() { applyColours(); }

void NightrigLookAndFeel::setHighContrast(bool hc) { highContrast_ = hc; applyColours(); }

void NightrigLookAndFeel::applyColours() {
    const auto& p = palette();
    setColour(juce::ResizableWindow::backgroundColourId, c(p.background));
    setColour(juce::Label::textColourId, c(p.text));
    setColour(juce::Slider::textBoxTextColourId, c(p.text));
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::Slider::rotarySliderFillColourId, c(p.violet));
    setColour(juce::Slider::rotarySliderOutlineColourId, c(p.outline));
    setColour(juce::ComboBox::backgroundColourId, c(p.surfaceRaised));
    setColour(juce::ComboBox::textColourId, c(p.text));
    setColour(juce::ComboBox::outlineColourId, c(p.outline));
    setColour(juce::ComboBox::arrowColourId, c(p.textDim));
    setColour(juce::PopupMenu::backgroundColourId, c(p.surface));
    setColour(juce::PopupMenu::textColourId, c(p.text));
    setColour(juce::PopupMenu::highlightedBackgroundColourId, c(p.violet).withAlpha(0.4f));
    setColour(juce::TextButton::buttonColourId, c(p.surfaceRaised));
    setColour(juce::TextButton::buttonOnColourId, c(p.violet));
    setColour(juce::TextButton::textColourOffId, c(p.text));
    setColour(juce::TextButton::textColourOnId, c(p.text));
    setColour(juce::ToggleButton::textColourId, c(p.text));
    setColour(juce::ToggleButton::tickColourId, c(p.teal));
    setColour(juce::CaretComponent::caretColourId, c(p.teal));
}

void NightrigLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end,
                                           juce::Slider& s) {
    const auto& p = palette();
    const auto bounds = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y), static_cast<float>(w), static_cast<float>(h)).reduced(4.0f);
    const float r = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float angle = start + pos * (end - start);
    const float track = juce::jmax(2.0f, r * 0.14f);

    juce::Path bg; bg.addCentredArc(centre.x, centre.y, r - track, r - track, 0.0f, start, end, true);
    g.setColour(c(p.outline)); g.strokePath(bg, juce::PathStrokeType(track, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path val; val.addCentredArc(centre.x, centre.y, r - track, r - track, 0.0f, start, angle, true);
    juce::ColourGradient grad(c(p.silver), centre.x - r, centre.y + r, c(p.teal), centre.x + r, centre.y - r, false);
    grad.addColour(0.5, c(p.violet));
    g.setGradientFill(grad);
    g.strokePath(val, juce::PathStrokeType(track, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const juce::Point<float> tip(centre.x + (r - track * 2.2f) * std::sin(angle), centre.y - (r - track * 2.2f) * std::cos(angle));
    g.setColour(c(p.text)); g.drawLine(juce::Line<float>(centre, tip), 1.6f);
    if (s.hasKeyboardFocus(true)) { g.setColour(c(p.teal)); g.drawEllipse(bounds.reduced(1.0f), 2.0f); }
}

void NightrigLookAndFeel::drawToggleButton(juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool) {
    const auto& p = palette();
    auto r = b.getLocalBounds().toFloat().reduced(2.0f);
    const bool on = b.getToggleState();
    g.setColour(on ? c(p.violet).withAlpha(0.85f) : c(p.surfaceRaised).brighter(highlighted ? 0.1f : 0.0f));
    g.fillRoundedRectangle(r, kCornerRadius);
    g.setColour(b.hasKeyboardFocus(true) ? c(p.teal) : c(p.outline));
    g.drawRoundedRectangle(r, kCornerRadius, b.hasKeyboardFocus(true) ? 2.0f : 1.0f);
    if (on) { g.setColour(c(p.amber)); g.fillEllipse(r.getX() + 6.0f, r.getCentreY() - 3.0f, 6.0f, 6.0f); } // amber "tube glow"
    g.setColour(c(p.text));
    g.setFont(juce::FontOptions(13.0f));
    g.drawFittedText(b.getButtonText(), r.toNearestInt().withTrimmedLeft(10), juce::Justification::centred, 1);
}

void NightrigLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour& col, bool highlighted, bool down) {
    const auto& p = palette();
    auto r = b.getLocalBounds().toFloat().reduced(1.0f);
    g.setColour(col.brighter(down ? 0.2f : highlighted ? 0.1f : 0.0f));
    g.fillRoundedRectangle(r, kCornerRadius);
    g.setColour(b.hasKeyboardFocus(true) ? c(p.teal) : c(p.outline));
    g.drawRoundedRectangle(r, kCornerRadius, b.hasKeyboardFocus(true) ? 2.0f : 1.0f);
}

} // namespace nightrig::ui

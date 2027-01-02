#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace nightrig::ui {

/** Slider whose arrow-key edits count as complete gestures, like mouse edits:
    hosts see them as touches and the undo history records them. */
class GestureSlider : public juce::Slider {
public:
    using juce::Slider::Slider;
    bool keyPressed(const juce::KeyPress& key) override {
        for (int code : { juce::KeyPress::upKey, juce::KeyPress::downKey, juce::KeyPress::leftKey, juce::KeyPress::rightKey })
            if (key.isKeyCode(code)) {
                const ScopedDragNotification gesture(*this);
                return juce::Slider::keyPressed(key);
            }
        return juce::Slider::keyPressed(key);
    }
};

} // namespace nightrig::ui

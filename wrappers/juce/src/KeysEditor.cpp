#include "KeysEditor.h"
#include "KeysPresetData.h"
#include "nightrig/core/State.h"
#include <algorithm>
#include <tuple>

namespace nightrig::juce_wrapper {

using juce::Colour;
static Colour col(uint32_t c) { return Colour(c); }
static const std::array<uint32_t, keysfx::kNumKeyboards> kTints = { 0xFFD9DBE8u, 0xFFD8A657u, 0xFF5FC9A8u, 0xFFE08A5Bu, 0xFFD96C75u, 0xFFE0C068u, 0xFFB08BE8u, 0xFFFF6B4Au };
static Colour tint(int keyboard) { return col(kTints[static_cast<size_t>(keyboard)]); }
static const keysfx::KeyboardModel& modelOf(int keyboard) { return keysfx::keyboards()[static_cast<size_t>(keyboard)]; }
static const juce::Rectangle<int> kStage(12, 156, 1016, 200);
static constexpr int kRows[] = { 380, 530, 680 }, kRowHeight = 142;

/** White and black keys; octave pattern starts at C. */
static void drawKeys(juce::Graphics& g, juce::Rectangle<float> r, int whites, Colour white, Colour black, float gap) {
    const float w = r.getWidth() / static_cast<float>(whites);
    g.setColour(white);
    for (int i = 0; i < whites; ++i) g.fillRoundedRectangle(r.getX() + w * static_cast<float>(i) + gap * 0.5f, r.getY(), w - gap, r.getHeight(), juce::jmin(3.0f, w * 0.15f));
    g.setColour(black);
    for (int i = 0; i + 1 < whites; ++i)
        if (const int k = i % 7; k != 2 && k != 6)
            g.fillRoundedRectangle(r.getX() + w * (static_cast<float>(i) + 0.69f), r.getY(), w * 0.62f, r.getHeight() * 0.6f, juce::jmin(2.0f, w * 0.1f));
}

// ---------------------------------------------------------------------------
KeyboardCard::KeyboardCard(int keyboard, ui::NightrigLookAndFeel& lnf) : juce::Button("keyboard"), keyboard_(keyboard), lnf_(lnf) {
    setTitle(modelOf(keyboard).name);
    setDescription(modelOf(keyboard).blurb);
}

void KeyboardCard::paintButton(juce::Graphics& g, bool highlighted, bool down) {
    const auto& p = lnf_.palette();
    const bool on = getToggleState(), focus = hasKeyboardFocus(true);
    const auto r = getLocalBounds().toFloat().reduced(2.0f);
    g.setColour(col(on ? p.surfaceRaised : p.surface).brighter(down ? 0.15f : highlighted ? 0.08f : 0.0f));
    g.fillRoundedRectangle(r, ui::kCornerRadius);
    if (on) {
        g.setGradientFill(juce::ColourGradient(tint(keyboard_).withAlpha(0.28f), 0.0f, r.getY(), tint(keyboard_).withAlpha(0.0f), 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle(r, ui::kCornerRadius);
    }
    g.setColour(focus ? col(p.teal) : on ? tint(keyboard_) : col(p.outline));
    g.drawRoundedRectangle(r, ui::kCornerRadius, focus || on ? 2.0f : 1.0f);
    auto t = getLocalBounds().reduced(10, 9);
    drawKeys(g, t.removeFromBottom(20).toFloat(), 14, tint(keyboard_).withAlpha(on ? 0.9f : 0.45f), col(p.background), 1.0f);
    g.setColour(on ? tint(keyboard_) : col(p.text));
    g.setFont(juce::FontOptions(15.0f, juce::Font::bold));
    g.drawFittedText(modelOf(keyboard_).name, t.removeFromTop(20), juce::Justification::topLeft, 1, 0.8f);
    g.setColour(col(p.textDim));
    g.setFont(juce::FontOptions(11.0f));
    g.drawFittedText(modelOf(keyboard_).blurb, t.withTrimmedBottom(5), juce::Justification::topLeft, 3, 0.9f);
}

// ---------------------------------------------------------------------------
void RotorView::show(float horn, float drum, bool on) {
    setVisible(on);
    const bool same = on == on_ && std::fabs(horn - horn_) < 1e-4f && std::fabs(drum - drum_) < 1e-4f;
    horn_ = horn; drum_ = drum; on_ = on;
    if (!same) repaint();
}

void RotorView::paint(juce::Graphics& g) {
    const auto& p = lnf_.palette();
    const auto centre = getLocalBounds().toFloat().getCentre();
    const float r = static_cast<float>(juce::jmin(getWidth(), getHeight())) * 0.5f - 2.0f;
    g.setColour(col(p.background).withAlpha(0.7f)); g.fillEllipse(centre.x - r, centre.y - r, 2 * r, 2 * r);
    g.setColour(col(p.silver).withAlpha(0.5f)); g.drawEllipse(centre.x - r, centre.y - r, 2 * r, 2 * r, 1.2f);
    // Drum: a dark disc with one scoop. Horn: a double trumpet of which one side speaks.
    juce::Path scoop; scoop.addPieSegment(centre.x - r * 0.86f, centre.y - r * 0.86f, r * 1.72f, r * 1.72f, -0.65f, 0.65f, 0.55f);
    g.setColour(col(p.violet).withAlpha(0.55f)); g.fillPath(scoop, juce::AffineTransform::rotation(-juce::MathConstants<float>::twoPi * drum_, centre.x, centre.y));
    juce::Path horn;
    horn.addQuadrilateral(centre.x - r * 0.05f, centre.y, centre.x + r * 0.05f, centre.y, centre.x + r * 0.24f, centre.y - r * 0.8f, centre.x - r * 0.24f, centre.y - r * 0.8f);
    juce::Path blind;
    blind.addQuadrilateral(centre.x - r * 0.05f, centre.y, centre.x + r * 0.05f, centre.y, centre.x + r * 0.18f, centre.y + r * 0.7f, centre.x - r * 0.18f, centre.y + r * 0.7f);
    const auto turn = juce::AffineTransform::rotation(juce::MathConstants<float>::twoPi * horn_, centre.x, centre.y);
    g.setColour(col(p.silver).withAlpha(0.3f)); g.fillPath(blind, turn);
    g.setColour(col(p.amber).withAlpha(0.95f)); g.fillPath(horn, turn);
    g.setColour(col(p.text).withAlpha(0.9f)); g.fillEllipse(centre.x - 4.0f, centre.y - 4.0f, 8.0f, 8.0f);
}

// ---------------------------------------------------------------------------
KeysEditor::KeysEditor(NightrigProcessor& p)
    : juce::AudioProcessorEditor(p), proc_(p), keys_(dynamic_cast<keysfx::NightrigKeysFx&>(p.module())), header_(p, lnf_, "Nightrig Keys FX") {
    setLookAndFeel(&lnf_);
    addAndMakeVisible(content_);
    content_.addAndMakeVisible(header_);
    header_.onScale = [this](float f) { setSize(juce::roundToInt(kWidth * f), juce::roundToInt(kHeight * f)); };

    for (int k = 0; k < keysfx::kNumKeyboards; ++k) {
        auto& c = cards_[static_cast<size_t>(k)];
        c = std::make_unique<KeyboardCard>(k, lnf_);
        c->onClick = [this, k] { selectKeyboard(k); };
        content_.addAndMakeVisible(*c);
    }
    for (int k = 0; k < keysfx::kNumVoiceKnobs; ++k) {
        voice_[static_cast<size_t>(k)] = std::make_unique<CaptionedKnob>(p, keysfx::NightrigKeysFx::voiceKnobId(k), "");
        content_.addChildComponent(*voice_[static_cast<size_t>(k)]);
    }
    inGain_ = std::make_unique<CaptionedKnob>(p, "in.gain", "Trim"); inGain_->setAccessibleName("Input Trim");
    outGain_ = std::make_unique<CaptionedKnob>(p, "out.gain", "Level"); outGain_->setAccessibleName("Output Gain");
    content_.addAndMakeVisible(*inGain_); content_.addAndMakeVisible(*outGain_);
    content_.addAndMakeVisible(inMeter_); content_.addAndMakeVisible(outMeter_); content_.addAndMakeVisible(rotor_);

    const auto effect = [&](const char* name, const char* on, const char* type, std::initializer_list<PedalPanel::Knob> k, uint32_t accent) {
        effects_.push_back(std::make_unique<PedalPanel>(p, lnf_, name, on, type, k, col(accent)));
        content_.addAndMakeVisible(*effects_.back());
    };
    effect("Compressor", "comp.on", nullptr, { { "comp.sustain", "Sustain" }, { "comp.level", "Level" } }, 0xFF8FB8DEu);
    effect("Wah", "wah.on", "wah.mode", { { "wah.position", "Position" }, { "wah.sense", "Sense" } }, 0xFFE0C068u);
    effect("Drive", "drive.on", "drive.type", { { "drive.gain", "Drive" }, { "drive.tone", "Tone" }, { "drive.level", "Level" } }, 0xFFE08A5Bu);
    effect("Layer", "layer.on", "layer.type", { { "layer.swell", "Swell" }, { "layer.release", "Release" }, { "layer.tone", "Tone" }, { "layer.level", "Level" }, { "layer.direct", "Dry" } }, 0xFFFF6B4Au);
    effect("Lo-Fi", "lofi.on", nullptr, { { "lofi.bits", "Bits" }, { "lofi.rate", "Sample Rate" }, { "lofi.mix", "Mix" } }, 0xFFA7C957u);
    effect("Chop", "chop.on", "chop.type", { { "chop.rate", "Slice" }, { "chop.shape", "Shape" }, { "chop.mix", "Mix" } }, 0xFFE573B5u);
    effect("Modulation", "mod.on", "mod.type", { { "mod.rate", "Rate" }, { "mod.depth", "Depth" }, { "mod.mix", "Mix" } }, 0xFFB08BE8u);
    effect("Rotary Speaker", "rotary.on", "rotary.speed", { { "rotary.balance", "Drum / Horn" }, { "rotary.accel", "Motor" }, { "rotary.distance", "Distance" }, { "rotary.spread", "Spread" } }, 0xFFFFA43Au);
    effect("Delay", "delay.on", "delay.mode", { { "delay.time", "Time" }, { "delay.feedback", "Repeats" }, { "delay.tone", "Tone" }, { "delay.mix", "Mix" } }, 0xFF5FC9A8u);
    effect("Reverb", "reverb.on", "reverb.type", { { "reverb.decay", "Decay" }, { "reverb.tone", "Tone" }, { "reverb.mix", "Mix" } }, 0xFF6FA8FFu);

    fillSounds();
    contrast_.setButtonText("High contrast");
    contrast_.onClick = [this] { lnf_.setHighContrast(contrast_.getToggleState()); sendLookAndFeelChange(); repaint(); };
    latency_.setFont(juce::FontOptions(11.0f)); latency_.setJustificationType(juce::Justification::centredRight);
    content_.addAndMakeVisible(contrast_); content_.addAndMakeVisible(latency_);

    layoutContent();
    showKeyboard(currentKeyboard());
    setWantsKeyboardFocus(true);
    setResizable(true, true);
    setResizeLimits(kWidth * 3 / 4, kHeight * 3 / 4, kWidth * 2, kHeight * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio(static_cast<double>(kWidth) / kHeight);
    setSize(kWidth, kHeight);
    timerCallback();
    startTimerHz(30);
}

KeysEditor::~KeysEditor() { setLookAndFeel(nullptr); }

// The parameter is the host-side truth; the module follows on the audio thread.
float KeysEditor::valueOf(const std::string& id) const { auto* q = proc_.parameterFor(id); return q->convertFrom0to1(q->getValue()); }
int KeysEditor::currentKeyboard() const { return juce::jlimit(0, keysfx::kNumKeyboards - 1, juce::roundToInt(valueOf("keys.type"))); }

void KeysEditor::selectKeyboard(int keyboard) {
    const int from = currentKeyboard();
    if (keyboard == from) return;
    auto& leaving = memory_[from];
    leaving = keysfx::NightrigKeysFx::starterSettings(from);
    for (auto& [id, v] : leaving) v = valueOf(id);
    if (memory_.find(keyboard) == memory_.end()) memory_[keyboard] = keysfx::NightrigKeysFx::starterSettings(keyboard);
    proc_.undoManager().beginNewTransaction(); // everything below undoes as one step
    for (const auto& [id, v] : memory_[keyboard]) {
        auto* q = proc_.parameterFor(id);
        q->beginChangeGesture();
        q->setValueNotifyingHost(q->convertTo0to1(v));
        q->endChangeGesture();
    }
    showKeyboard(keyboard);
}

void KeysEditor::fillSounds() {
    for (int i = 0; i < KeysPresetData::namedResourceListSize; ++i) {
        int size = 0;
        const char* data = KeysPresetData::getNamedResource(KeysPresetData::namedResourceList[i], size);
        keysfx::NightrigKeysFx probe;
        const std::string text(data, static_cast<size_t>(size));
        const auto r = probe.loadState(text);
        jassert(r.ok);
        if (const auto name = r.meta.find("name"); r.ok && name != r.meta.end())
            soundList_.push_back({ name->second, text, probe.params().getInt(probe.params().indexOf("keys.type")) });
    }
    std::sort(soundList_.begin(), soundList_.end(), [](const Sound& a, const Sound& b) { return std::tie(a.keyboard, a.name) < std::tie(b.keyboard, b.name); });
    int section = -1;
    for (size_t i = 0; i < soundList_.size(); ++i) {
        if (soundList_[i].keyboard != section) { section = soundList_[i].keyboard; sounds_.addSectionHeading(modelOf(section).name); }
        sounds_.addItem(soundList_[i].name, static_cast<int>(i) + 1);
    }
    sounds_.setTextWhenNothingSelected("Factory sounds");
    sounds_.setTitle("Factory sounds");
    sounds_.onChange = [this] { loadSound(sounds_.getSelectedId() - 1); };
    content_.addAndMakeVisible(sounds_);
}

void KeysEditor::loadSound(int index) {
    if (index < 0 || index >= static_cast<int>(soundList_.size())) return;
    const auto& s = soundList_[static_cast<size_t>(index)];
    if (proc_.loadStateUndoable(s.text)) showKeyboard(s.keyboard);
}

void KeysEditor::showKeyboard(int keyboard) {
    shown_ = keyboard;
    if (const int i = sounds_.getSelectedId() - 1; i >= 0 && soundList_[static_cast<size_t>(i)].keyboard != keyboard) sounds_.setSelectedId(0, juce::dontSendNotification);
    for (int i = 0; i < keysfx::kNumKeyboards; ++i) cards_[static_cast<size_t>(i)]->setToggleState(i == keyboard, juce::dontSendNotification);
    const auto& labels = modelOf(keyboard).labels;
    auto row = juce::Rectangle<int>(kStage.getX() + 330, kStage.getY() + 12, 520, 112);
    int count = 0; for (auto* l : labels) count += l != nullptr ? 1 : 0;
    row = row.withSizeKeepingCentre(104 * count, row.getHeight());
    for (size_t k = 0; k < voice_.size(); ++k) {
        voice_[k]->setVisible(labels[k] != nullptr);
        if (labels[k] == nullptr) continue;
        voice_[k]->setCaption(labels[k]);
        voice_[k]->setBounds(row.removeFromLeft(104));
    }
    content_.repaint();
}

void KeysEditor::timerCallback() {
    if (const int k = currentKeyboard(); k != shown_) showKeyboard(k); // preset, automation or undo
    const float in = keys_.inputPeak();
    inMeter_.push(in);
    outMeter_.push(keys_.outputPeak());
    const float target = juce::jlimit(0.0f, 1.0f, (juce::Decibels::gainToDecibels(in, -60.0f) + 50.0f) / 45.0f), previous = glow_;
    glow_ += (target > glow_ ? 0.5f : 0.08f) * (target - glow_);
    if (std::fabs(glow_ - previous) > 0.004f) content_.repaint(kStage.withTop(kStage.getBottom() - 84));
    rotor_.show(keys_.hornAngle(), keys_.drumAngle(), valueOf("rotary.on") > 0.5f);
    const int lat = keys_.latencySamples();
    latency_.setText("Latency " + juce::String(lat) + " smp (" + juce::String(1000.0 * lat / juce::jmax(1.0, keys_.sampleRate()), 1) + " ms)", juce::dontSendNotification);
}

bool KeysEditor::keyPressed(const juce::KeyPress& k) {
    if (k == juce::KeyPress('z', juce::ModifierKeys::commandModifier, 0)) { proc_.undo(); return true; }
    if (k == juce::KeyPress('z', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier, 0)) { proc_.redo(); return true; }
    if (k == juce::KeyPress('b', juce::ModifierKeys::noModifiers, 0)) { header_.toggleBypass(); return true; }
    const int number = k.getTextCharacter() - '1'; // keys 1..8 pick a keyboard
    if (k.getModifiers() == juce::ModifierKeys() && number >= 0 && number < keysfx::kNumKeyboards) { selectKeyboard(number); return true; }
    return false;
}

// ---------------------------------------------------------------------------
void KeysEditor::paint(juce::Graphics& g) { g.fillAll(col(lnf_.palette().background)); }

void KeysEditor::resized() {
    content_.setBounds(0, 0, kWidth, kHeight);
    content_.setTransform(juce::AffineTransform::scale(static_cast<float>(getWidth()) / kWidth, static_cast<float>(getHeight()) / kHeight));
}

void KeysEditor::layoutContent() {
    header_.setBounds(12, 8, kWidth - 24, 34);
    for (int k = 0; k < keysfx::kNumKeyboards; ++k) {
        const int left = 10 + k * 1020 / keysfx::kNumKeyboards, right = 10 + (k + 1) * 1020 / keysfx::kNumKeyboards;
        cards_[static_cast<size_t>(k)]->setBounds(left, 50, right - left - 1, 98);
    }
    rotor_.setBounds(kStage.getRight() - 140, kStage.getY() + 14, 118, 118);
    const auto row = [&](size_t first, size_t count, int y, int left, int right) {
        int knobs = 0; for (size_t i = first; i < first + count; ++i) knobs += effects_[i]->numKnobs();
        const int space = right - left - 8 * (static_cast<int>(count) - 1);
        for (size_t i = first; i < first + count; ++i) {
            const int w = space * effects_[i]->numKnobs() / knobs;
            effects_[i]->setBounds(left, y, w, kRowHeight);
            left += w + 8;
        }
    };
    row(0, 4, kRows[0], 120, 1028);
    row(4, 3, kRows[1], 12, 1028);
    row(7, 3, kRows[2], 12, 920);
    inGain_->setBounds(18, kRows[0] + 24, 68, 110); inMeter_.setBounds(90, kRows[0] + 24, 12, 106);
    outGain_->setBounds(934, kRows[2] + 24, 68, 110); outMeter_.setBounds(1006, kRows[2] + 24, 12, 106);
    sounds_.setBounds(kStage.getX() + 22, kStage.getY() + 98, 250, 26);
    contrast_.setBounds(12, kHeight - 32, 122, 24);
    latency_.setBounds(kWidth - 232, kHeight - 32, 220, 22);
}

void KeysEditor::paintStage(juce::Graphics& g, juce::Rectangle<float> r) {
    const auto& p = lnf_.palette();
    const int k = juce::jmax(0, shown_);
    const auto accent = tint(k);
    g.setGradientFill(juce::ColourGradient(col(p.surfaceRaised).brighter(0.08f), 0, r.getY(), col(p.surface).darker(0.3f), 0, r.getBottom(), false));
    g.fillRoundedRectangle(r, 12.0f);
    g.setColour(accent.withAlpha(0.65f)); g.drawRoundedRectangle(r.reduced(1.0f), 12.0f, 1.6f);
    auto text = r.reduced(24.0f, 16.0f).withWidth(300.0f).toNearestInt();
    g.setColour(accent); g.setFont(juce::FontOptions(27.0f, juce::Font::bold));
    g.drawFittedText(modelOf(k).name, text.removeFromTop(34), juce::Justification::centredLeft, 1, 0.8f);
    text.removeFromTop(4);
    g.setColour(col(p.textDim)); g.setFont(juce::FontOptions(14.0f));
    g.drawFittedText(modelOf(k).blurb, text.removeFromTop(40), juce::Justification::topLeft, 2, 1.0f);
    // Keyboard along the lower edge; light from behind follows the playing level.
    auto keys = r.reduced(16.0f, 12.0f); keys = keys.removeFromBottom(54.0f);
    g.setGradientFill(juce::ColourGradient(col(p.amber).withAlpha(0.10f + 0.75f * glow_), 0, keys.getY() - 1.0f, col(p.amber).withAlpha(0.0f), 0, keys.getY() - 14.0f, false));
    g.fillRect(keys.withTop(keys.getY() - 14.0f).withHeight(14.0f));
    drawKeys(g, keys, 52, col(p.silver).interpolatedWith(accent, 0.25f).withAlpha(0.9f), col(p.background).darker(0.4f), 1.4f);
    g.setGradientFill(juce::ColourGradient(col(p.amber).withAlpha(0.45f * glow_), 0, keys.getY(), col(p.amber).withAlpha(0.0f), 0, keys.getBottom(), false));
    g.fillRect(keys);
}

void KeysEditor::paintContent(juce::Graphics& g) {
    const auto& p = lnf_.palette();
    g.setGradientFill(juce::ColourGradient(col(p.background), 0, 0, col(p.background).darker(0.4f), 0, static_cast<float>(kHeight), false));
    g.fillAll();
    paintStage(g, kStage.toFloat());
    for (const auto& [r, title] : { std::pair<juce::Rectangle<int>, const char*>{ { 12, kRows[0], 100, kRowHeight }, "INPUT" }, { { 928, kRows[2], 100, kRowHeight }, "OUTPUT" } }) {
        g.setColour(col(p.surface)); g.fillRoundedRectangle(r.toFloat(), ui::kCornerRadius);
        g.setColour(col(p.outline)); g.drawRoundedRectangle(r.toFloat().reduced(0.5f), ui::kCornerRadius, 1.0f);
        g.setColour(col(p.textDim)); g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        g.drawText(title, r.reduced(10, 6).removeFromTop(14), juce::Justification::centredLeft);
    }
    g.setColour(col(p.textDim)); g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    g.drawText("EFFECTS IN SIGNAL ORDER", 14, 361, 300, 16, juce::Justification::centredLeft);
}

} // namespace nightrig::juce_wrapper

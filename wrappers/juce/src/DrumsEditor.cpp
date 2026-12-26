#include "DrumsEditor.h"
#include "DrumPresetData.h"
#include "nightrig/core/State.h"
#include <algorithm>
#include <tuple>

namespace nightrig::juce_wrapper {

using juce::Colour;
static Colour col(uint32_t c) { return Colour(c); }
static const std::array<uint32_t, drumfx::kNumDrums> kTints = { 0xFFD9DBE8u, 0xFFE08A5Bu, 0xFFE0C068u, 0xFFD96C75u, 0xFF8FD0E8u, 0xFFA7C957u, 0xFFB08BE8u, 0xFFFF6B4Au };
static Colour tint(int drum) { return col(kTints[static_cast<size_t>(drum)]); }
static const drumfx::DrumModel& modelOf(int drum) { return drumfx::drums()[static_cast<size_t>(drum)]; }
static const juce::Rectangle<int> kStage(12, 156, 1016, 200);
static constexpr int kRows[] = { 380, 530, 680 }, kRowHeight = 142;

// ---------------------------------------------------------------------------
void KitView::show(int drum, float glow, float flash) {
    const bool same = drum == drum_ && std::fabs(glow - glow_) < 0.004f && std::fabs(flash - flash_) < 0.004f;
    if (same) return;
    drum_ = drum; glow_ = glow; flash_ = flash;
    repaint();
}

// Positions in a 200 x 150 field; the drummer sits at the bottom.
struct Piece { float x, y, r; bool cymbal; unsigned drums; }; // drums: bit per kind of track that lights it
static constexpr unsigned bit(int d) { return 1u << d; }
static constexpr unsigned kWhole = bit(0) | bit(7);
static constexpr Piece kKit[] = {
    { 34, 30, 25, true, kWhole | bit(4) },   // crash
    { 168, 34, 27, true, kWhole | bit(4) },  // ride
    { 24, 92, 18, true, kWhole | bit(4) },   // hats
    { 100, 66, 31, false, kWhole | bit(1) | bit(6) }, // kick
    { 62, 106, 21, false, kWhole | bit(2) | bit(6) }, // snare
    { 76, 40, 16, false, kWhole | bit(3) },  // high tom
    { 122, 40, 18, false, kWhole | bit(3) }, // mid tom
    { 146, 104, 25, false, kWhole | bit(3) },// floor tom
    { 186, 92, 11, false, bit(5) },          // percussion
    { 186, 118, 11, false, bit(5) },
};

void KitView::draw(juce::Graphics& g, juce::Rectangle<float> r, int drum, Colour lit, Colour dim, float glow) {
    const float s = juce::jmin(r.getWidth() / 200.0f, r.getHeight() / 136.0f);
    const float left = r.getCentreX() - 100.0f * s, top = r.getCentreY() - 68.0f * s;
    for (const auto& p : kKit) {
        const bool on = (p.drums & bit(drum)) != 0;
        const auto area = juce::Rectangle<float>(2.0f * p.r * s, 2.0f * p.r * s).withCentre({ left + p.x * s, top + p.y * s });
        const auto c = on ? lit : dim;
        if (on && glow > 0.01f) { g.setColour(lit.withAlpha(0.35f * glow)); g.fillEllipse(area.expanded((2.0f + 5.0f * glow) * s)); }
        g.setColour(c.withAlpha(on ? 0.35f + 0.5f * glow : 0.10f)); g.fillEllipse(area);
        g.setColour(c.withAlpha(on ? 0.95f : 0.35f)); g.drawEllipse(area, juce::jmax(1.0f, 1.6f * s));
        if (p.cymbal) { g.drawEllipse(area.reduced(p.r * 0.5f * s), juce::jmax(0.6f, 0.7f * s)); g.fillEllipse(area.reduced(p.r * 0.82f * s)); }
        else g.drawEllipse(area.reduced(p.r * 0.16f * s), juce::jmax(0.5f, 0.6f * s));
    }
}

void KitView::paint(juce::Graphics& g) {
    const auto& p = lnf_.palette();
    draw(g, getLocalBounds().toFloat().reduced(6.0f), drum_, tint(drum_).interpolatedWith(col(p.amber), flash_), col(p.silver), juce::jmin(1.0f, glow_ + flash_));
}

// ---------------------------------------------------------------------------
DrumCard::DrumCard(int drum, ui::NightrigLookAndFeel& lnf) : juce::Button("drum"), drum_(drum), lnf_(lnf) {
    setTitle(modelOf(drum).name);
    setDescription(modelOf(drum).blurb);
}

void DrumCard::paintButton(juce::Graphics& g, bool highlighted, bool down) {
    const auto& p = lnf_.palette();
    const bool on = getToggleState(), focus = hasKeyboardFocus(true);
    const auto r = getLocalBounds().toFloat().reduced(2.0f);
    g.setColour(col(on ? p.surfaceRaised : p.surface).brighter(down ? 0.15f : highlighted ? 0.08f : 0.0f));
    g.fillRoundedRectangle(r, ui::kCornerRadius);
    if (on) {
        g.setGradientFill(juce::ColourGradient(tint(drum_).withAlpha(0.28f), 0.0f, r.getY(), tint(drum_).withAlpha(0.0f), 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle(r, ui::kCornerRadius);
    }
    g.setColour(focus ? col(p.teal) : on ? tint(drum_) : col(p.outline));
    g.drawRoundedRectangle(r, ui::kCornerRadius, focus || on ? 2.0f : 1.0f);
    auto t = getLocalBounds().reduced(10, 9);
    KitView::draw(g, t.removeFromBottom(34).toFloat(), drum_, tint(drum_).withAlpha(on ? 1.0f : 0.7f), col(p.silver), on ? 0.5f : 0.0f);
    g.setColour(on ? tint(drum_) : col(p.text));
    g.setFont(juce::FontOptions(15.0f, juce::Font::bold));
    g.drawFittedText(modelOf(drum_).name, t.removeFromTop(20), juce::Justification::topLeft, 1, 0.8f);
    g.setColour(col(p.textDim));
    g.setFont(juce::FontOptions(11.0f));
    g.drawFittedText(modelOf(drum_).blurb, t, juce::Justification::topLeft, 2, 0.95f);
}

// ---------------------------------------------------------------------------
static constexpr const char* kVoiceCaptions[drumfx::kNumVoiceKnobs] = { "Tune", "Body", "Attack", "Sustain", "Tone", "Width" };

DrumsEditor::DrumsEditor(NightrigProcessor& p)
    : juce::AudioProcessorEditor(p), proc_(p), drums_(dynamic_cast<drumfx::NightrigDrumFx&>(p.module())), header_(p, lnf_, "Nightrig Drum FX") {
    setLookAndFeel(&lnf_);
    addAndMakeVisible(content_);
    content_.addAndMakeVisible(header_);
    header_.onScale = [this](float f) { setSize(juce::roundToInt(kWidth * f), juce::roundToInt(kHeight * f)); };

    for (int k = 0; k < drumfx::kNumDrums; ++k) {
        auto& c = cards_[static_cast<size_t>(k)];
        c = std::make_unique<DrumCard>(k, lnf_);
        c->onClick = [this, k] { selectDrum(k); };
        content_.addAndMakeVisible(*c);
    }
    for (int k = 0; k < drumfx::kNumVoiceKnobs; ++k) {
        voice_[static_cast<size_t>(k)] = std::make_unique<CaptionedKnob>(p, drumfx::NightrigDrumFx::voiceKnobId(k), kVoiceCaptions[k]);
        content_.addAndMakeVisible(*voice_[static_cast<size_t>(k)]);
    }
    inGain_ = std::make_unique<CaptionedKnob>(p, "in.gain", "Trim"); inGain_->setAccessibleName("Input Trim");
    outGain_ = std::make_unique<CaptionedKnob>(p, "out.gain", "Level"); outGain_->setAccessibleName("Output Gain");
    content_.addAndMakeVisible(*inGain_); content_.addAndMakeVisible(*outGain_);
    content_.addAndMakeVisible(inMeter_); content_.addAndMakeVisible(outMeter_); content_.addAndMakeVisible(kit_);

    const auto effect = [&](const char* name, const char* on, const char* type, std::initializer_list<PedalPanel::Knob> k, uint32_t accent) {
        effects_.push_back(std::make_unique<PedalPanel>(p, lnf_, name, on, type, k, col(accent)));
        content_.addAndMakeVisible(*effects_.back());
    };
    effect("Gate", "gate.on", nullptr, { { "gate.threshold", "Threshold" }, { "gate.hold", "Hold" }, { "gate.release", "Release" }, { "gate.range", "Range" } }, 0xFFA7C957u);
    effect("Compressor", "comp.on", nullptr, { { "comp.squash", "Squash" }, { "comp.attack", "Attack" }, { "comp.release", "Release" }, { "comp.mix", "Mix" }, { "comp.level", "Level" } }, 0xFF8FB8DEu);
    effect("Drive", "drive.on", "drive.type", { { "drive.gain", "Drive" }, { "drive.tone", "Tone" }, { "drive.level", "Level" }, { "drive.mix", "Mix" } }, 0xFFE08A5Bu);
    effect("Layer", "layer.on", "layer.type", { { "layer.focus", "Listens to" }, { "layer.sense", "Sense" }, { "layer.tune", "Tune" }, { "layer.decay", "Decay" }, { "layer.level", "Level" }, { "layer.direct", "Dry" } }, 0xFFFF6B4Au);
    effect("Lo-Fi", "lofi.on", nullptr, { { "lofi.bits", "Bits" }, { "lofi.rate", "Sample Rate" }, { "lofi.mix", "Mix" } }, 0xFFE0C068u);
    effect("Chop", "chop.on", "chop.type", { { "chop.rate", "Slice" }, { "chop.shape", "Shape" }, { "chop.mix", "Mix" } }, 0xFFE573B5u);
    effect("Modulation", "mod.on", "mod.type", { { "mod.rate", "Rate" }, { "mod.depth", "Depth" }, { "mod.mix", "Mix" } }, 0xFFB08BE8u);
    effect("Delay", "delay.on", "delay.mode", { { "delay.sync", "Sync" }, { "delay.time", "Time" }, { "delay.feedback", "Repeats" }, { "delay.tone", "Tone" }, { "delay.mix", "Mix" } }, 0xFF5FC9A8u);
    effect("Reverb", "reverb.on", "reverb.type", { { "reverb.decay", "Decay" }, { "reverb.tone", "Tone" }, { "reverb.hold", "Gate Hold" }, { "reverb.mix", "Mix" } }, 0xFF6FA8FFu);

    fillSounds();
    contrast_.setButtonText("High contrast");
    contrast_.onClick = [this] { lnf_.setHighContrast(contrast_.getToggleState()); sendLookAndFeelChange(); repaint(); };
    latency_.setFont(juce::FontOptions(11.0f)); latency_.setJustificationType(juce::Justification::centredRight);
    activity_.setFont(juce::FontOptions(12.0f)); activity_.setTitle("Gate and compressor activity");
    content_.addAndMakeVisible(activity_); content_.addAndMakeVisible(contrast_); content_.addAndMakeVisible(latency_);

    layoutContent();
    showDrum(currentDrum());
    setWantsKeyboardFocus(true);
    setResizable(true, true);
    setResizeLimits(kWidth * 3 / 4, kHeight * 3 / 4, kWidth * 2, kHeight * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio(static_cast<double>(kWidth) / kHeight);
    setSize(kWidth, kHeight);
    timerCallback();
    startTimerHz(30);
}

DrumsEditor::~DrumsEditor() { setLookAndFeel(nullptr); }

// The parameter is the host-side truth; the module follows on the audio thread.
float DrumsEditor::valueOf(const std::string& id) const { auto* q = proc_.parameterFor(id); return q->convertFrom0to1(q->getValue()); }
int DrumsEditor::currentDrum() const { return juce::jlimit(0, drumfx::kNumDrums - 1, juce::roundToInt(valueOf("drum.type"))); }

void DrumsEditor::selectDrum(int drum) {
    const int from = currentDrum();
    if (drum == from) return;
    auto& leaving = memory_[from];
    leaving = drumfx::NightrigDrumFx::starterSettings(from);
    for (auto& [id, v] : leaving) v = valueOf(id);
    if (memory_.find(drum) == memory_.end()) memory_[drum] = drumfx::NightrigDrumFx::starterSettings(drum);
    proc_.undoManager().beginNewTransaction(); // everything below undoes as one step
    for (const auto& [id, v] : memory_[drum]) {
        auto* q = proc_.parameterFor(id);
        q->beginChangeGesture();
        q->setValueNotifyingHost(q->convertTo0to1(v));
        q->endChangeGesture();
    }
    showDrum(drum);
}

void DrumsEditor::fillSounds() {
    for (int i = 0; i < DrumPresetData::namedResourceListSize; ++i) {
        int size = 0;
        const char* data = DrumPresetData::getNamedResource(DrumPresetData::namedResourceList[i], size);
        drumfx::NightrigDrumFx probe;
        const std::string text(data, static_cast<size_t>(size));
        const auto r = probe.loadState(text);
        jassert(r.ok);
        if (const auto name = r.meta.find("name"); r.ok && name != r.meta.end())
            soundList_.push_back({ name->second, text, probe.params().getInt(probe.params().indexOf("drum.type")) });
    }
    std::sort(soundList_.begin(), soundList_.end(), [](const Sound& a, const Sound& b) { return std::tie(a.drum, a.name) < std::tie(b.drum, b.name); });
    int section = -1;
    for (size_t i = 0; i < soundList_.size(); ++i) {
        if (soundList_[i].drum != section) { section = soundList_[i].drum; sounds_.addSectionHeading(modelOf(section).name); }
        sounds_.addItem(soundList_[i].name, static_cast<int>(i) + 1);
    }
    sounds_.setTextWhenNothingSelected("Factory sounds");
    sounds_.setTitle("Factory sounds");
    sounds_.onChange = [this] { loadSound(sounds_.getSelectedId() - 1); };
    content_.addAndMakeVisible(sounds_);
}

void DrumsEditor::loadSound(int index) {
    if (index < 0 || index >= static_cast<int>(soundList_.size())) return;
    const auto& s = soundList_[static_cast<size_t>(index)];
    if (proc_.loadStateUndoable(s.text)) showDrum(s.drum);
}

void DrumsEditor::showDrum(int drum) {
    shown_ = drum;
    if (const int i = sounds_.getSelectedId() - 1; i >= 0 && soundList_[static_cast<size_t>(i)].drum != drum) sounds_.setSelectedId(0, juce::dontSendNotification);
    for (int i = 0; i < drumfx::kNumDrums; ++i) cards_[static_cast<size_t>(i)]->setToggleState(i == drum, juce::dontSendNotification);
    content_.repaint();
}

void DrumsEditor::timerCallback() {
    if (const int k = currentDrum(); k != shown_) showDrum(k); // preset, automation or undo
    const float in = drums_.inputPeak();
    inMeter_.push(in);
    outMeter_.push(drums_.outputPeak());
    const float target = juce::jlimit(0.0f, 1.0f, (juce::Decibels::gainToDecibels(in, -60.0f) + 50.0f) / 45.0f);
    glow_ += (target > glow_ ? 0.5f : 0.08f) * (target - glow_);
    const int hits = drums_.layerHits();
    flash_ = hits != hits_ ? 1.0f : flash_ * 0.75f;
    hits_ = hits;
    kit_.show(shown_, glow_, flash_ < 0.01f ? 0.0f : flash_);
    juce::String text;
    if (valueOf("gate.on") > 0.5f) text << (drums_.gateGain() > 0.5f ? "Gate open" : "Gate closed");
    if (valueOf("comp.on") > 0.5f) text << (text.isEmpty() ? "" : "   ") << "Compressor " << juce::String(drums_.reductionDb() < 0.05f ? 0.0 : -static_cast<double>(drums_.reductionDb()), 1) << " dB";
    activity_.setText(text, juce::dontSendNotification);
    const int lat = drums_.latencySamples();
    latency_.setText("Latency " + juce::String(lat) + " smp (" + juce::String(1000.0 * lat / juce::jmax(1.0, drums_.sampleRate()), 1) + " ms)", juce::dontSendNotification);
}

bool DrumsEditor::keyPressed(const juce::KeyPress& k) {
    if (k == juce::KeyPress('z', juce::ModifierKeys::commandModifier, 0)) { proc_.undo(); return true; }
    if (k == juce::KeyPress('z', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier, 0)) { proc_.redo(); return true; }
    if (k == juce::KeyPress('b', juce::ModifierKeys::noModifiers, 0)) { header_.toggleBypass(); return true; }
    const int number = k.getTextCharacter() - '1'; // keys 1..8 pick a drum
    if (k.getModifiers() == juce::ModifierKeys() && number >= 0 && number < drumfx::kNumDrums) { selectDrum(number); return true; }
    return false;
}

// ---------------------------------------------------------------------------
void DrumsEditor::paint(juce::Graphics& g) { g.fillAll(col(lnf_.palette().background)); }

void DrumsEditor::resized() {
    content_.setBounds(0, 0, kWidth, kHeight);
    content_.setTransform(juce::AffineTransform::scale(static_cast<float>(getWidth()) / kWidth, static_cast<float>(getHeight()) / kHeight));
}

void DrumsEditor::layoutContent() {
    header_.setBounds(12, 8, kWidth - 24, 34);
    for (int k = 0; k < drumfx::kNumDrums; ++k) {
        const int left = 10 + k * 1020 / drumfx::kNumDrums, right = 10 + (k + 1) * 1020 / drumfx::kNumDrums;
        cards_[static_cast<size_t>(k)]->setBounds(left, 50, right - left - 1, 98);
    }
    for (int k = 0; k < drumfx::kNumVoiceKnobs; ++k) voice_[static_cast<size_t>(k)]->setBounds(kStage.getX() + 286 + 84 * k, kStage.getY() + 44, 84, 112);
    kit_.setBounds(kStage.getRight() - 214, kStage.getY() + 14, 206, 172);
    const auto row = [&](size_t first, size_t count, int y, int left, int right) {
        int knobs = 0; for (size_t i = first; i < first + count; ++i) knobs += effects_[i]->numKnobs();
        const int space = right - left - 8 * (static_cast<int>(count) - 1);
        for (size_t i = first; i < first + count; ++i) {
            const int w = space * effects_[i]->numKnobs() / knobs;
            effects_[i]->setBounds(left, y, w, kRowHeight);
            left += w + 8;
        }
    };
    row(0, 3, kRows[0], 120, 1028);
    row(3, 3, kRows[1], 12, 1028);
    row(6, 3, kRows[2], 12, 920);
    inGain_->setBounds(18, kRows[0] + 24, 68, 110); inMeter_.setBounds(90, kRows[0] + 24, 12, 106);
    outGain_->setBounds(934, kRows[2] + 24, 68, 110); outMeter_.setBounds(1006, kRows[2] + 24, 12, 106);
    sounds_.setBounds(kStage.getX() + 22, kStage.getY() + 108, 246, 26);
    activity_.setBounds(kStage.getX() + 18, kStage.getY() + 146, 254, 22);
    contrast_.setBounds(12, kHeight - 32, 122, 24);
    latency_.setBounds(kWidth - 232, kHeight - 32, 220, 22);
}

void DrumsEditor::paintStage(juce::Graphics& g, juce::Rectangle<float> r) {
    const auto& p = lnf_.palette();
    const int k = juce::jmax(0, shown_);
    const auto accent = tint(k);
    g.setGradientFill(juce::ColourGradient(col(p.surfaceRaised).brighter(0.08f), 0, r.getY(), col(p.surface).darker(0.3f), 0, r.getBottom(), false));
    g.fillRoundedRectangle(r, 12.0f);
    g.setColour(accent.withAlpha(0.65f)); g.drawRoundedRectangle(r.reduced(1.0f), 12.0f, 1.6f);
    auto text = r.reduced(24.0f, 16.0f).withWidth(250.0f).toNearestInt();
    g.setColour(accent); g.setFont(juce::FontOptions(27.0f, juce::Font::bold));
    g.drawFittedText(modelOf(k).name, text.removeFromTop(34), juce::Justification::centredLeft, 1, 0.8f);
    text.removeFromTop(4);
    g.setColour(col(p.textDim)); g.setFont(juce::FontOptions(14.0f));
    g.drawFittedText(modelOf(k).blurb, text.removeFromTop(40), juce::Justification::topLeft, 2, 1.0f);
}

void DrumsEditor::paintContent(juce::Graphics& g) {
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

#include "AcousticEditor.h"
#include "AcousticPresetData.h"
#include "nightrig/core/State.h"
#include <algorithm>
#include <tuple>

namespace nightrig::juce_wrapper {

using juce::Colour;
static Colour col(uint32_t c) { return Colour(c); }
static constexpr std::array<uint32_t, static_cast<size_t>(acousticfx::Family::kCount)> kTints = { 0xFFE0A458u, 0xFFD9796Cu, 0xFFF0CF65u, 0xFF7FC8A9u, 0xFF8FB8F0u };
static const acousticfx::InstrumentModel& modelOf(int instrument) { return acousticfx::instruments()[static_cast<size_t>(instrument)]; }
static Colour tint(int instrument) { return col(kTints[static_cast<size_t>(modelOf(instrument).family)]); }
static const juce::Rectangle<int> kStage(12, 178, 1016, 186);
static constexpr int kRows[] = { 388, 536, 684 }, kRowHeight = 140;

// ---------------------------------------------------------------------------
void InstrumentView::show(int instrument, float glow) {
    if (instrument == instrument_ && std::fabs(glow - glow_) < 0.004f) return;
    instrument_ = instrument; glow_ = glow;
    repaint();
}

// Own line drawings, each in a field of 200 x 80. fill: solid shapes, line: strokes.
struct Drawing { juce::Path fill, line; };

/** A waisted body lying on its side, neck to the right. */
static void addWaisted(Drawing& d, float x, float y, float length, float lower, float upper, float neck, float sound) {
    juce::Path p;
    const float w = x + 0.52f * length, end = x + length, waist = 0.62f * upper;
    p.startNewSubPath(x, y);
    p.cubicTo(x, y - 1.25f * lower, x + 0.40f * length, y - 1.15f * lower, w, y - waist);
    p.cubicTo(w + 0.12f * length, y - 1.2f * upper, end, y - 1.2f * upper, end, y);
    p.cubicTo(end, y + 1.2f * upper, w + 0.12f * length, y + 1.2f * upper, w, y + waist);
    p.cubicTo(x + 0.40f * length, y + 1.15f * lower, x, y + 1.25f * lower, x, y);
    p.closeSubPath();
    d.fill.addPath(p);
    if (sound > 0.0f) d.line.addEllipse(x + 0.6f * length - sound, y - sound, 2.0f * sound, 2.0f * sound);
    else for (float side : { -1.0f, 1.0f }) { // f-holes
        const float fy = y + side * 0.42f * lower, fx = x + 0.42f * length;
        d.line.startNewSubPath(fx, fy + side * 2.0f); d.line.cubicTo(fx + 4.0f, fy - side * 3.0f, fx + 0.10f * length, fy + side * 3.0f, fx + 0.16f * length, fy - side * 2.0f);
    }
    d.fill.addRectangle(end - 1.0f, y - 2.2f, neck, 4.4f);
    d.fill.addRoundedRectangle(end + neck - 1.0f, y - 4.0f, 14.0f, 8.0f, 2.0f);
    d.line.startNewSubPath(x + 0.24f * length, y); d.line.lineTo(end + neck, y);
}

static void addBell(juce::Path& p, float x, float y, float length, float mouth) { // opens to the right
    p.startNewSubPath(x, y - 2.0f);
    p.cubicTo(x + 0.6f * length, y - 2.5f, x + 0.85f * length, y - 0.35f * mouth, x + length, y - mouth);
    p.lineTo(x + length, y + mouth);
    p.cubicTo(x + 0.85f * length, y + 0.35f * mouth, x + 0.6f * length, y + 2.5f, x, y + 2.0f);
    p.closeSubPath();
}

static void addTrumpet(Drawing& d, float x, float y, float s) {
    d.fill.addRectangle(x, y - 1.5f * s, 62.0f * s, 3.0f * s); d.fill.addRoundedRectangle(x - 5.0f * s, y - 4.0f * s, 6.0f * s, 8.0f * s, 2.0f);
    addBell(d.fill, x + 60.0f * s, y, 58.0f * s, 17.0f * s);
    d.line.addRoundedRectangle(x + 22.0f * s, y, 58.0f * s, 17.0f * s, 8.0f * s);
    for (float v : { 38.0f, 47.0f, 56.0f }) { d.fill.addRoundedRectangle(x + v * s, y - 7.0f * s, 6.0f * s, 27.0f * s, 2.0f); d.fill.addRectangle(x + (v + 2.0f) * s, y - 12.0f * s, 2.0f * s, 6.0f * s); }
}

static void addPipe(Drawing& d, float y, float r, bool bell) {
    d.fill.addRoundedRectangle(14.0f, y - r, bell ? 146.0f : 172.0f, 2.0f * r, r);
    if (bell) addBell(d.fill, 150.0f, y, 34.0f, 3.0f * r);
    for (int k = 0; k < 7; ++k) d.line.addEllipse(66.0f + 14.0f * static_cast<float>(k), y - 0.6f * r, 1.2f * r, 1.2f * r);
}

static Drawing drawingOf(int instrument) {
    Drawing d;
    switch (instrument) {
        case 0: addWaisted(d, 14, 40, 92, 30, 23, 66, 9); break;
        case 1: addWaisted(d, 20, 40, 86, 29, 24, 60, 8.5f); d.line.addRectangle(44, 31, 4, 18); break;
        case 2: { // a teardrop and a drum head
            juce::Path p; p.startNewSubPath(10, 24); p.cubicTo(8, -4, 48, 6, 66, 21); p.lineTo(66, 27); p.cubicTo(48, 42, 8, 52, 10, 24); p.closeSubPath();
            d.fill.addPath(p); d.fill.addRectangle(64, 22, 60, 4); d.fill.addRoundedRectangle(122, 19, 14, 10, 2); d.line.addEllipse(34, 18, 12, 12);
            d.fill.addEllipse(150 - 24, 34, 44, 44); d.line.addEllipse(131, 39, 34, 34); d.fill.addRectangle(60, 54, 68, 4); d.fill.addRoundedRectangle(48, 51, 14, 10, 2); break; }
        case 3: { // harp
            d.line.startNewSubPath(66, 74); d.line.lineTo(66, 10); d.line.cubicTo(84, 2, 96, 26, 138, 12); d.line.lineTo(70, 76);
            juce::Path p; p.startNewSubPath(66, 78); p.lineTo(134, 10); p.lineTo(144, 16); p.lineTo(78, 78); p.closeSubPath(); d.fill.addPath(p);
            for (int k = 0; k < 9; ++k) { const float x = 73.0f + 6.4f * static_cast<float>(k); d.line.startNewSubPath(x, 10.0f + 0.12f * (x - 66.0f)); d.line.lineTo(x, 78.0f - (x - 66.0f)); }
            break; }
        case 4: { // cimbalom with two beaters
            juce::Path p; p.startNewSubPath(44, 22); p.lineTo(156, 22); p.lineTo(184, 70); p.lineTo(16, 70); p.closeSubPath(); d.fill.addPath(p);
            for (int k = 0; k < 7; ++k) { const float t = static_cast<float>(k) / 6.0f, y = 28.0f + 36.0f * t, in = 6.0f + 22.0f * (1.0f - t); d.line.startNewSubPath(16.0f + in, y); d.line.lineTo(184.0f - in, y); }
            d.fill.addEllipse(84, 16, 9, 6); d.line.startNewSubPath(88, 18); d.line.lineTo(60, 4); d.fill.addEllipse(110, 16, 9, 6); d.line.startNewSubPath(114, 18); d.line.lineTo(142, 4); break; }
        case 5: addWaisted(d, 30, 34, 72, 21, 17, 48, 0); d.line.startNewSubPath(20, 70); d.line.lineTo(182, 62); break;
        case 6: addWaisted(d, 18, 36, 96, 31, 25, 56, 0); d.line.startNewSubPath(18, 36); d.line.lineTo(2, 36); d.line.startNewSubPath(20, 76); d.line.lineTo(186, 72); break;
        case 7: for (int k = 0; k < 3; ++k) addWaisted(d, 14.0f + 26.0f * static_cast<float>(k), 14.0f + 25.0f * static_cast<float>(k), 56, 13, 10.5f, 34, 0);
            break;
        case 8: addTrumpet(d, 34, 36, 1.15f); break;
        case 9: // trombone
            addBell(d.fill, 96, 24, 74, 21); d.line.startNewSubPath(98, 24); d.line.lineTo(34, 24); d.line.cubicTo(18, 24, 18, 46, 34, 46); d.line.lineTo(92, 46);
            d.line.addRoundedRectangle(74, 46, 112, 16, 8); d.fill.addRoundedRectangle(66, 41, 6, 10, 2); d.line.startNewSubPath(96, 24); d.line.lineTo(96, 46); break;
        case 10: addTrumpet(d, 14, 18, 0.72f); addTrumpet(d, 58, 38, 0.72f); addTrumpet(d, 102, 58, 0.72f); break;
        case 11: { // saxophone
            juce::Path p; p.startNewSubPath(54, 8); p.lineTo(74, 4); p.cubicTo(84, 4, 86, 10, 88, 16); p.lineTo(112, 60); p.cubicTo(118, 70, 130, 66, 130, 54); p.lineTo(124, 30); p.lineTo(156, 24);
            p.lineTo(148, 62); p.cubicTo(142, 84, 108, 84, 98, 68); p.lineTo(78, 18); p.cubicTo(76, 11, 72, 11, 56, 13); p.closeSubPath(); d.fill.addPath(p);
            for (int k = 0; k < 5; ++k) d.line.addEllipse(82.0f + 5.0f * static_cast<float>(k), 20.0f + 9.0f * static_cast<float>(k), 7, 7);
            break; }
        case 12: addPipe(d, 26, 4.5f, false); addPipe(d, 56, 6.0f, false); break;
        case 13: addPipe(d, 24, 5.0f, true); addPipe(d, 58, 3.8f, true); break;
        case 14: // accordion
            d.fill.addRoundedRectangle(24, 8, 44, 64, 5); d.fill.addRoundedRectangle(138, 8, 38, 64, 5);
            for (int k = 0; k < 7; ++k) { const float x = 68.0f + 10.0f * static_cast<float>(k); d.line.startNewSubPath(x, 12); d.line.lineTo(x + 5.0f, 8); d.line.lineTo(x + 10.0f, 12); d.line.startNewSubPath(x, 68); d.line.lineTo(x + 5.0f, 72); d.line.lineTo(x + 10.0f, 68); d.line.startNewSubPath(x + 5.0f, 8); d.line.lineTo(x + 5.0f, 72); }
            for (int k = 0; k < 7; ++k) d.line.addRectangle(28.0f, 13.0f + 8.0f * static_cast<float>(k), 14.0f, 6.0f);
            for (int k = 0; k < 10; ++k) d.line.addEllipse(149.0f + 11.0f * static_cast<float>(k % 2), 14.0f + 11.0f * static_cast<float>(k / 2), 5, 5);
            break;
        default: // harmonica
            d.fill.addRoundedRectangle(22, 24, 156, 32, 7);
            for (int k = 0; k < 10; ++k) d.line.addRectangle(34.0f + 13.4f * static_cast<float>(k), 35.0f, 9.0f, 10.0f);
            break;
    }
    return d;
}

void InstrumentView::draw(juce::Graphics& g, juce::Rectangle<float> r, int instrument, Colour colour, float glow) {
    const auto d = drawingOf(instrument);
    const float s = juce::jmin(r.getWidth() / 200.0f, r.getHeight() / 80.0f);
    const auto t = juce::AffineTransform::scale(s).translated(r.getCentreX() - 100.0f * s, r.getCentreY() - 40.0f * s);
    if (glow > 0.01f) for (float w : { 14.0f, 8.0f, 4.0f }) { g.setColour(colour.withAlpha(0.10f * glow)); g.strokePath(d.fill, juce::PathStrokeType(w, juce::PathStrokeType::curved), t); }
    g.setColour(colour.withAlpha(0.22f + 0.45f * glow)); g.fillPath(d.fill, t);
    g.setColour(colour); g.strokePath(d.fill, juce::PathStrokeType(juce::jmax(1.0f, 1.3f * s) / s), t);
    g.setColour(colour.withAlpha(0.8f)); g.strokePath(d.line, juce::PathStrokeType(juce::jmax(0.8f, 1.0f * s) / s), t);
}

void InstrumentView::paint(juce::Graphics& g) { draw(g, getLocalBounds().toFloat().reduced(10.0f), instrument_, tint(instrument_), juce::jmin(1.0f, glow_)); }

// ---------------------------------------------------------------------------
InstrumentCard::InstrumentCard(int instrument, ui::NightrigLookAndFeel& lnf) : juce::Button("instrument"), instrument_(instrument), lnf_(lnf) {
    setTitle(modelOf(instrument).name);
    setDescription(modelOf(instrument).blurb);
}

void InstrumentCard::paintButton(juce::Graphics& g, bool highlighted, bool down) {
    const auto& p = lnf_.palette();
    const bool on = getToggleState(), focus = hasKeyboardFocus(true);
    const auto r = getLocalBounds().toFloat().reduced(2.0f);
    g.setColour(col(on ? p.surfaceRaised : p.surface).brighter(down ? 0.15f : highlighted ? 0.08f : 0.0f));
    g.fillRoundedRectangle(r, ui::kCornerRadius);
    if (on) {
        g.setGradientFill(juce::ColourGradient(tint(instrument_).withAlpha(0.28f), 0.0f, r.getY(), tint(instrument_).withAlpha(0.0f), 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle(r, ui::kCornerRadius);
    }
    g.setColour(focus ? col(p.teal) : on ? tint(instrument_) : col(p.outline));
    g.drawRoundedRectangle(r, ui::kCornerRadius, focus || on ? 2.0f : 1.0f);
    auto t = getLocalBounds().reduced(8, 6);
    g.setColour(on ? tint(instrument_) : col(p.text));
    g.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    g.drawFittedText(modelOf(instrument_).name, t.removeFromTop(17), juce::Justification::centred, 1, 0.8f);
    InstrumentView::draw(g, t.toFloat().reduced(0.0f, 1.0f), instrument_, tint(instrument_).withAlpha(on ? 1.0f : 0.75f), on ? 0.4f : 0.0f);
}

// ---------------------------------------------------------------------------
static constexpr const char* kVoiceCaptions[acousticfx::kNumVoiceKnobs] = { "Warmth", "Presence", "Air", "Attack", "Tame", "Width" };

AcousticEditor::AcousticEditor(NightrigProcessor& p)
    : juce::AudioProcessorEditor(p), proc_(p), fx_(dynamic_cast<acousticfx::NightrigAcousticFx&>(p.module())), header_(p, lnf_, "Nightrig Acoustic FX") {
    setLookAndFeel(&lnf_);
    addAndMakeVisible(content_);
    content_.addAndMakeVisible(header_);
    header_.onScale = [this](float f) { setSize(juce::roundToInt(kWidth * f), juce::roundToInt(kHeight * f)); };

    for (int k = 0; k < acousticfx::kNumInstruments; ++k) {
        auto& c = cards_[static_cast<size_t>(k)];
        c = std::make_unique<InstrumentCard>(k, lnf_);
        c->onClick = [this, k] { selectInstrument(k); };
        content_.addAndMakeVisible(*c);
    }
    for (int k = 0; k < acousticfx::kNumVoiceKnobs; ++k) {
        voice_[static_cast<size_t>(k)] = std::make_unique<CaptionedKnob>(p, acousticfx::NightrigAcousticFx::voiceKnobId(k), kVoiceCaptions[k]);
        content_.addAndMakeVisible(*voice_[static_cast<size_t>(k)]);
    }
    inGain_ = std::make_unique<CaptionedKnob>(p, "in.gain", "Trim"); inGain_->setAccessibleName("Input Trim");
    outGain_ = std::make_unique<CaptionedKnob>(p, "out.gain", "Level"); outGain_->setAccessibleName("Output Gain");
    content_.addAndMakeVisible(*inGain_); content_.addAndMakeVisible(*outGain_);
    content_.addAndMakeVisible(inMeter_); content_.addAndMakeVisible(outMeter_); content_.addAndMakeVisible(view_);

    const auto effect = [&](const char* name, const char* on, const char* type, std::initializer_list<PedalPanel::Knob> k, uint32_t accent) {
        effects_.push_back(std::make_unique<PedalPanel>(p, lnf_, name, on, type, k, col(accent)));
        content_.addAndMakeVisible(*effects_.back());
    };
    effect("Compressor", "comp.on", nullptr, { { "comp.sustain", "Sustain" }, { "comp.level", "Level" }, { "comp.mix", "Mix" } }, 0xFF8FB8DEu);
    effect("Swell", "swell.on", nullptr, { { "swell.time", "Time" }, { "swell.mix", "Mix" } }, 0xFFA7C957u);
    effect("Body", "body.on", "body.type", { { "body.size", "Size" }, { "body.ring", "Ring" }, { "body.mix", "Mix" } }, 0xFFE0A458u);
    effect("Mute", "mute.on", "mute.type", { { "mute.close", "Close" }, { "mute.motion", "Motion" }, { "mute.level", "Level" } }, 0xFFF0CF65u);
    effect("Drive", "drive.on", "drive.type", { { "drive.gain", "Drive" }, { "drive.tone", "Tone" }, { "drive.level", "Level" }, { "drive.mix", "Mix" } }, 0xFFE08A5Bu);
    effect("Harmony", "harmony.on", "harmony.type", { { "harmony.detune", "Detune" }, { "harmony.tone", "Tone" }, { "harmony.level", "Level" }, { "harmony.direct", "Dry" } }, 0xFFFF8A73u);
    effect("Resonant Strings", "strings.on", "strings.type", { { "strings.key", "Key" }, { "strings.decay", "Decay" }, { "strings.tone", "Tone" }, { "strings.level", "Level" } }, 0xFF7FC8A9u);
    effect("Ensemble", "ensemble.on", "ensemble.type", { { "ensemble.players", "Players" }, { "ensemble.detune", "Detune" }, { "ensemble.width", "Width" }, { "ensemble.mix", "Mix" } }, 0xFFE573B5u);
    effect("Modulation", "mod.on", "mod.type", { { "mod.rate", "Rate" }, { "mod.depth", "Depth" }, { "mod.mix", "Mix" } }, 0xFFB08BE8u);
    effect("Delay", "delay.on", "delay.mode", { { "delay.sync", "Sync" }, { "delay.time", "Time" }, { "delay.feedback", "Repeats" }, { "delay.tone", "Tone" }, { "delay.mix", "Mix" } }, 0xFF5FC9A8u);
    effect("Reverb", "reverb.on", "reverb.type", { { "reverb.decay", "Decay" }, { "reverb.tone", "Tone" }, { "reverb.mix", "Mix" } }, 0xFF6FA8FFu);

    fillSounds();
    contrast_.setButtonText("High contrast");
    contrast_.onClick = [this] { lnf_.setHighContrast(contrast_.getToggleState()); sendLookAndFeelChange(); repaint(); };
    latency_.setFont(juce::FontOptions(11.0f)); latency_.setJustificationType(juce::Justification::centredRight);
    activity_.setFont(juce::FontOptions(12.0f)); activity_.setTitle("Tame and mute activity");
    content_.addAndMakeVisible(activity_); content_.addAndMakeVisible(contrast_); content_.addAndMakeVisible(latency_);

    layoutContent();
    showInstrument(currentInstrument());
    setWantsKeyboardFocus(true);
    setResizable(true, true);
    setResizeLimits(kWidth * 3 / 4, kHeight * 3 / 4, kWidth * 2, kHeight * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio(static_cast<double>(kWidth) / kHeight);
    setSize(kWidth, kHeight);
    timerCallback();
    startTimerHz(30);
}

AcousticEditor::~AcousticEditor() { setLookAndFeel(nullptr); }

// The parameter is the host-side truth; the module follows on the audio thread.
float AcousticEditor::valueOf(const std::string& id) const { auto* q = proc_.parameterFor(id); return q->convertFrom0to1(q->getValue()); }
int AcousticEditor::currentInstrument() const { return juce::jlimit(0, acousticfx::kNumInstruments - 1, juce::roundToInt(valueOf("instrument.type"))); }

void AcousticEditor::selectInstrument(int instrument) {
    const int from = currentInstrument();
    if (instrument == from) return;
    auto& leaving = memory_[from];
    leaving = acousticfx::NightrigAcousticFx::starterSettings(from);
    for (auto& [id, v] : leaving) v = valueOf(id);
    if (memory_.find(instrument) == memory_.end()) memory_[instrument] = acousticfx::NightrigAcousticFx::starterSettings(instrument);
    proc_.undoManager().beginNewTransaction(); // everything below undoes as one step
    for (const auto& [id, v] : memory_[instrument]) {
        auto* q = proc_.parameterFor(id);
        q->beginChangeGesture();
        q->setValueNotifyingHost(q->convertTo0to1(v));
        q->endChangeGesture();
    }
    showInstrument(instrument);
}

void AcousticEditor::fillSounds() {
    for (int i = 0; i < AcousticPresetData::namedResourceListSize; ++i) {
        int size = 0;
        const char* data = AcousticPresetData::getNamedResource(AcousticPresetData::namedResourceList[i], size);
        acousticfx::NightrigAcousticFx probe;
        const std::string text(data, static_cast<size_t>(size));
        const auto r = probe.loadState(text);
        jassert(r.ok);
        if (const auto name = r.meta.find("name"); r.ok && name != r.meta.end())
            soundList_.push_back({ name->second, text, probe.params().getInt(probe.params().indexOf("instrument.type")) });
    }
    std::sort(soundList_.begin(), soundList_.end(), [](const Sound& a, const Sound& b) { return std::tie(a.instrument, a.name) < std::tie(b.instrument, b.name); });
    int section = -1;
    for (size_t i = 0; i < soundList_.size(); ++i) {
        if (soundList_[i].instrument != section) { section = soundList_[i].instrument; sounds_.addSectionHeading(modelOf(section).name); }
        sounds_.addItem(soundList_[i].name, static_cast<int>(i) + 1);
    }
    sounds_.setTextWhenNothingSelected("Factory sounds");
    sounds_.setTitle("Factory sounds");
    sounds_.onChange = [this] { loadSound(sounds_.getSelectedId() - 1); };
    content_.addAndMakeVisible(sounds_);
}

void AcousticEditor::loadSound(int index) {
    if (index < 0 || index >= static_cast<int>(soundList_.size())) return;
    const auto& s = soundList_[static_cast<size_t>(index)];
    if (proc_.loadStateUndoable(s.text)) showInstrument(s.instrument);
}

void AcousticEditor::showInstrument(int instrument) {
    shown_ = instrument;
    if (const int i = sounds_.getSelectedId() - 1; i >= 0 && soundList_[static_cast<size_t>(i)].instrument != instrument) sounds_.setSelectedId(0, juce::dontSendNotification);
    for (int i = 0; i < acousticfx::kNumInstruments; ++i) cards_[static_cast<size_t>(i)]->setToggleState(i == instrument, juce::dontSendNotification);
    content_.repaint();
}

void AcousticEditor::timerCallback() {
    if (const int k = currentInstrument(); k != shown_) showInstrument(k); // preset, automation or undo
    const float in = fx_.inputPeak();
    inMeter_.push(in);
    outMeter_.push(fx_.outputPeak());
    const float target = juce::jlimit(0.0f, 1.0f, (juce::Decibels::gainToDecibels(in, -60.0f) + 50.0f) / 45.0f);
    glow_ += (target > glow_ ? 0.5f : 0.08f) * (target - glow_);
    view_.show(shown_, glow_ < 0.01f ? 0.0f : glow_);
    juce::String text;
    if (valueOf("voice.tame") > 0.0f) text << "Noise tamed " << juce::String(fx_.tamedDb() < 0.05f ? 0.0 : -static_cast<double>(fx_.tamedDb()), 1) << " dB";
    if (valueOf("mute.on") > 0.5f) text << (text.isEmpty() ? "" : "   ") << "Mute " << juce::roundToInt(100.0f * fx_.muteClosed()) << "% closed";
    activity_.setText(text, juce::dontSendNotification);
    const int lat = fx_.latencySamples();
    latency_.setText("Latency " + juce::String(lat) + " smp (" + juce::String(1000.0 * lat / juce::jmax(1.0, fx_.sampleRate()), 1) + " ms)", juce::dontSendNotification);
}

bool AcousticEditor::keyPressed(const juce::KeyPress& k) {
    if (k == juce::KeyPress('z', juce::ModifierKeys::commandModifier, 0)) { proc_.undo(); return true; }
    if (k == juce::KeyPress('z', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier, 0)) { proc_.redo(); return true; }
    if (k == juce::KeyPress('b', juce::ModifierKeys::noModifiers, 0)) { header_.toggleBypass(); return true; }
    return false;
}

// ---------------------------------------------------------------------------
void AcousticEditor::paint(juce::Graphics& g) { g.fillAll(col(lnf_.palette().background)); }

void AcousticEditor::resized() {
    content_.setBounds(0, 0, kWidth, kHeight);
    content_.setTransform(juce::AffineTransform::scale(static_cast<float>(getWidth()) / kWidth, static_cast<float>(getHeight()) / kHeight));
}

void AcousticEditor::layoutContent() {
    header_.setBounds(12, 8, kWidth - 24, 34);
    for (int k = 0; k < acousticfx::kNumInstruments; ++k) {
        const int column = k % 8, left = 10 + column * 1020 / 8, right = 10 + (column + 1) * 1020 / 8;
        cards_[static_cast<size_t>(k)]->setBounds(left, k < 8 ? 48 : 112, right - left - 1, 62);
    }
    for (int k = 0; k < acousticfx::kNumVoiceKnobs; ++k) voice_[static_cast<size_t>(k)]->setBounds(kStage.getX() + 286 + 80 * k, kStage.getY() + 37, 80, 112);
    view_.setBounds(kStage.getRight() - 246, kStage.getY() + 22, 236, 142);
    const auto row = [&](size_t first, size_t count, int y, int left, int right) {
        int knobs = 0; for (size_t i = first; i < first + count; ++i) knobs += effects_[i]->numKnobs();
        const int space = right - left - 8 * (static_cast<int>(count) - 1);
        for (size_t i = first; i < first + count; ++i) {
            const int w = space * effects_[i]->numKnobs() / knobs;
            effects_[i]->setBounds(left, y, w, kRowHeight);
            left += w + 8;
        }
    };
    row(0, 5, kRows[0], 120, 1028);
    row(5, 3, kRows[1], 12, 1028);
    row(8, 3, kRows[2], 12, 920);
    inGain_->setBounds(18, kRows[0] + 24, 68, 110); inMeter_.setBounds(90, kRows[0] + 24, 12, 106);
    outGain_->setBounds(934, kRows[2] + 24, 68, 110); outMeter_.setBounds(1006, kRows[2] + 24, 12, 106);
    sounds_.setBounds(kStage.getX() + 22, kStage.getY() + 104, 246, 26);
    activity_.setBounds(kStage.getX() + 18, kStage.getY() + 142, 260, 22);
    contrast_.setBounds(12, kHeight - 32, 122, 24);
    latency_.setBounds(kWidth - 232, kHeight - 32, 220, 22);
}

void AcousticEditor::paintStage(juce::Graphics& g, juce::Rectangle<float> r) {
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

void AcousticEditor::paintContent(juce::Graphics& g) {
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
    g.drawText("EFFECTS IN SIGNAL ORDER", 14, 368, 300, 16, juce::Justification::centredLeft);
}

} // namespace nightrig::juce_wrapper

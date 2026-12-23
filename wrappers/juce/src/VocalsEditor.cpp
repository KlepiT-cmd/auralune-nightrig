#include "VocalsEditor.h"
#include "VocalPresetData.h"
#include "nightrig/core/State.h"
#include <algorithm>
#include <tuple>

namespace nightrig::juce_wrapper {

using juce::Colour;
static Colour col(uint32_t c) { return Colour(c); }
static const std::array<uint32_t, vocalfx::kNumVoices> kTints = { 0xFFD9DBE8u, 0xFFE08A5Bu, 0xFFE0C068u, 0xFFD96C75u, 0xFF8FD0E8u, 0xFFA7C957u, 0xFFB08BE8u, 0xFFFF6B4Au };
static Colour tint(int voice) { return col(kTints[static_cast<size_t>(voice)]); }
static const vocalfx::VoiceModel& modelOf(int voice) { return vocalfx::voices()[static_cast<size_t>(voice)]; }
static const juce::Rectangle<int> kStage(12, 150, 1156, 166);
static constexpr int kRows[] = { 338, 465, 592, 719 }, kRowHeight = 121;

// ---------------------------------------------------------------------------
void PitchView::push(float sung, float tuned) {
    sung_[static_cast<size_t>(write_)] = sung;
    tuned_[static_cast<size_t>(write_)] = tuned;
    write_ = (write_ + 1) % kPoints;
    if (sung > 0.0f) centre_ += 0.06f * (0.5f * (sung + tuned) - centre_);
    repaint();
}

void PitchView::show(int key, int scale, bool tuning, Colour accent) { key_ = key; scale_ = scale; tuning_ = tuning; accent_ = accent; }

void PitchView::paint(juce::Graphics& g) {
    static const char* const kNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const auto& p = lnf_.palette();
    const auto frame = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(col(p.background).withAlpha(0.75f)); g.fillRoundedRectangle(frame, 8.0f);
    juce::Graphics::ScopedSaveState clip(g);
    g.reduceClipRegion(getLocalBounds().reduced(2));
    constexpr float kSpan = 14.0f; // semitones from bottom to top
    const float step = frame.getHeight() / kSpan;
    const auto y = [&](float note) { return frame.getCentreY() - (note - centre_) * step; };
    const int low = static_cast<int>(std::floor(centre_ - 0.5f * kSpan)) - 1, high = low + static_cast<int>(kSpan) + 3;
    g.setFont(juce::FontOptions(9.5f));
    for (int n = low; n <= high; ++n) {
        if (n < 0 || vocalfx::nearestNote(n, key_, static_cast<vocalfx::Scale>(scale_)) != n) continue;
        const bool root = n % 12 == key_;
        g.setColour(root ? accent_.withAlpha(0.35f) : col(p.outline).withAlpha(0.8f));
        g.drawHorizontalLine(juce::roundToInt(y(static_cast<float>(n))), 32.0f, frame.getRight());
        g.setColour(root ? accent_ : col(p.textDim));
        g.drawText(juce::String(kNames[n % 12]) + juce::String(n / 12 - 1), juce::Rectangle<float>(4.0f, y(static_cast<float>(n)) - 6.0f, 26.0f, 12.0f), juce::Justification::centredRight);
    }
    const float left = 36.0f, dx = (frame.getRight() - left - 6.0f) / (kPoints - 1);
    const auto line = [&](const std::array<float, kPoints>& v, Colour c, float width) {
        juce::Path path; bool open = false; float last = 0.0f;
        for (int i = 0; i < kPoints; ++i) {
            const float note = v[static_cast<size_t>((write_ + i) % kPoints)];
            if (note <= 0.0f) { open = false; continue; }
            const juce::Point<float> at(left + dx * static_cast<float>(i), y(note));
            if (open && std::fabs(note - last) < 5.0f) path.lineTo(at);
            else { path.startNewSubPath(at); path.lineTo(at.translated(0.5f, 0.0f)); }
            open = true; last = note;
        }
        g.setColour(c); g.strokePath(path, juce::PathStrokeType(width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    line(sung_, tuning_ ? col(p.silver).withAlpha(0.55f) : accent_, tuning_ ? 1.4f : 2.6f);
    if (tuning_) line(tuned_, accent_, 2.6f);
}

/** The microphone of a voice: 0 studio, 1 on stage, 2 in a cupped hand, 3 a group, 4 broadcast arm, 5 synthetic. */
static void drawMicrophone(juce::Graphics& g, juce::Rectangle<float> r, int kind, Colour c) {
    const float s = r.getHeight() / 34.0f, x = r.getCentreX(), y = r.getY();
    const auto stroke = [&](float w) { return juce::PathStrokeType(w * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded); };
    const auto studio = [&](float cx, float size, Colour ink) {
        const auto body = juce::Rectangle<float>(11.0f * size * s, 19.0f * size * s).withCentre({ cx, y + 14.0f * s });
        g.setColour(ink.withMultipliedAlpha(0.25f)); g.fillRoundedRectangle(body, 5.0f * size * s);
        g.setColour(ink); g.drawRoundedRectangle(body, 5.0f * size * s, 1.3f * s);
        for (int i = 1; i <= 3; ++i) g.drawLine(body.getX() + 2.0f * s, body.getY() + 3.2f * static_cast<float>(i) * size * s, body.getRight() - 2.0f * s, body.getY() + 3.2f * static_cast<float>(i) * size * s, 0.7f * s);
        juce::Path stand; stand.addCentredArc(cx, y + 15.0f * s, 9.0f * size * s, 12.0f * size * s, 0.0f, juce::MathConstants<float>::pi * 0.5f, juce::MathConstants<float>::pi * 1.5f, true);
        stand.startNewSubPath(cx, y + (15.0f + 12.0f * size) * s); stand.lineTo(cx, y + 33.0f * s); stand.startNewSubPath(cx - 5.0f * s, y + 33.0f * s); stand.lineTo(cx + 5.0f * s, y + 33.0f * s);
        g.strokePath(stand, stroke(1.2f));
    };
    const auto hand = [&](float angle, bool cupped) {
        const auto turn = juce::AffineTransform::rotation(angle, x, y + 17.0f * s);
        juce::Path head, handle;
        head.addEllipse(x - 6.5f * s, y + 1.0f * s, 13.0f * s, 13.0f * s);
        handle.startNewSubPath(x - 4.2f * s, y + 14.5f * s); handle.lineTo(x + 4.2f * s, y + 14.5f * s); handle.lineTo(x + 2.4f * s, y + 33.0f * s); handle.lineTo(x - 2.4f * s, y + 33.0f * s); handle.closeSubPath();
        head.applyTransform(turn); handle.applyTransform(turn);
        g.setColour(c.withMultipliedAlpha(0.25f)); g.fillPath(head); g.fillPath(handle);
        g.setColour(c); g.strokePath(head, stroke(1.3f)); g.strokePath(handle, stroke(1.3f));
        if (cupped) for (int i = 0; i < 3; ++i) {
            juce::Path wave; const float k = 11.0f + 4.0f * static_cast<float>(i);
            wave.addCentredArc(x + 7.0f * s, y + 9.0f * s, k * s, k * s, 0.0f, 0.75f, 1.85f, true);
            g.setColour(c.withMultipliedAlpha(0.9f - 0.25f * static_cast<float>(i))); g.strokePath(wave, stroke(1.2f));
        }
    };
    switch (kind) {
        case 1: hand(0.45f, false); break;
        case 2: hand(-0.55f, true); break;
        case 3: studio(x - 17.0f * s, 0.78f, c.withMultipliedAlpha(0.7f)); studio(x + 17.0f * s, 0.78f, c.withMultipliedAlpha(0.7f)); studio(x, 1.0f, c); break;
        case 4: {
            juce::Path arm; arm.startNewSubPath(x - 24.0f * s, y + 33.0f * s); arm.lineTo(x - 14.0f * s, y + 5.0f * s); arm.lineTo(x + 2.0f * s, y + 10.0f * s);
            g.setColour(c); g.strokePath(arm, stroke(1.4f));
            const auto body = juce::Rectangle<float>(20.0f * s, 11.0f * s).withPosition(x + 1.0f * s, y + 8.0f * s);
            g.setColour(c.withMultipliedAlpha(0.25f)); g.fillRoundedRectangle(body, 4.0f * s); g.setColour(c); g.drawRoundedRectangle(body, 4.0f * s, 1.3f * s);
            for (int i = 1; i <= 3; ++i) g.drawVerticalLine(juce::roundToInt(body.getRight() - 2.6f * static_cast<float>(i) * s), body.getY() + 2.0f * s, body.getBottom() - 2.0f * s);
            break;
        }
        case 5:
            g.setColour(c);
            for (int i = 0; i < 9; ++i) {
                static constexpr float kBars[] = { 8, 16, 11, 25, 31, 20, 27, 13, 7 };
                const float h = kBars[i] * s, left = x + (static_cast<float>(i) - 4.0f) * 5.0f * s;
                g.fillRoundedRectangle(left - 1.4f * s, y + 17.0f * s - 0.5f * h, 2.8f * s, h, 1.4f * s);
            }
            break;
        default: studio(x, 1.0f, c); break;
    }
}
static constexpr int kMicrophones[vocalfx::kNumVoices] = { 0, 0, 1, 1, 2, 3, 4, 5 };

// ---------------------------------------------------------------------------
VoiceCard::VoiceCard(int voice, ui::NightrigLookAndFeel& lnf) : juce::Button("voice"), voice_(voice), lnf_(lnf) {
    setTitle(modelOf(voice).name);
    setDescription(modelOf(voice).blurb);
}

void VoiceCard::paintButton(juce::Graphics& g, bool highlighted, bool down) {
    const auto& p = lnf_.palette();
    const bool on = getToggleState(), focus = hasKeyboardFocus(true);
    const auto r = getLocalBounds().toFloat().reduced(2.0f);
    g.setColour(col(on ? p.surfaceRaised : p.surface).brighter(down ? 0.15f : highlighted ? 0.08f : 0.0f));
    g.fillRoundedRectangle(r, ui::kCornerRadius);
    if (on) {
        g.setGradientFill(juce::ColourGradient(tint(voice_).withAlpha(0.28f), 0.0f, r.getY(), tint(voice_).withAlpha(0.0f), 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle(r, ui::kCornerRadius);
    }
    g.setColour(focus ? col(p.teal) : on ? tint(voice_) : col(p.outline));
    g.drawRoundedRectangle(r, ui::kCornerRadius, focus || on ? 2.0f : 1.0f);
    auto t = getLocalBounds().reduced(10, 9);
    drawMicrophone(g, t.removeFromBottom(32).toFloat(), kMicrophones[voice_], tint(voice_).withAlpha(on ? 1.0f : 0.7f));
    g.setColour(on ? tint(voice_) : col(p.text));
    g.setFont(juce::FontOptions(15.0f, juce::Font::bold));
    g.drawFittedText(modelOf(voice_).name, t.removeFromTop(20), juce::Justification::topLeft, 1, 0.8f);
    g.setColour(col(p.textDim));
    g.setFont(juce::FontOptions(11.0f));
    g.drawFittedText(modelOf(voice_).blurb, t, juce::Justification::topLeft, 2, 0.95f);
}

// ---------------------------------------------------------------------------
static constexpr const char* kVoiceCaptions[vocalfx::kNumVoiceKnobs] = { "Chest", "Nose", "Presence", "Air", "Width" };

VocalsEditor::VocalsEditor(NightrigProcessor& p)
    : juce::AudioProcessorEditor(p), proc_(p), vocals_(dynamic_cast<vocalfx::NightrigVocalFx&>(p.module())), header_(p, lnf_, "Nightrig Vocal FX") {
    setLookAndFeel(&lnf_);
    addAndMakeVisible(content_);
    content_.addAndMakeVisible(header_);
    header_.onScale = [this](float f) { setSize(juce::roundToInt(kWidth * f), juce::roundToInt(kHeight * f)); };

    for (int k = 0; k < vocalfx::kNumVoices; ++k) {
        auto& c = cards_[static_cast<size_t>(k)];
        c = std::make_unique<VoiceCard>(k, lnf_);
        c->onClick = [this, k] { selectVoice(k); };
        content_.addAndMakeVisible(*c);
    }
    for (int k = 0; k < vocalfx::kNumVoiceKnobs; ++k) {
        tone_[static_cast<size_t>(k)] = std::make_unique<CaptionedKnob>(p, vocalfx::NightrigVocalFx::voiceKnobId(k), kVoiceCaptions[k]);
        content_.addAndMakeVisible(*tone_[static_cast<size_t>(k)]);
    }
    inGain_ = std::make_unique<CaptionedKnob>(p, "in.gain", "Trim"); inGain_->setAccessibleName("Input Trim");
    outGain_ = std::make_unique<CaptionedKnob>(p, "out.gain", "Level"); outGain_->setAccessibleName("Output Gain");
    content_.addAndMakeVisible(*inGain_); content_.addAndMakeVisible(*outGain_);
    content_.addAndMakeVisible(inMeter_); content_.addAndMakeVisible(outMeter_); content_.addAndMakeVisible(pitch_);

    const auto effect = [&](const char* name, const char* on, const char* type, std::initializer_list<PedalPanel::Knob> k, uint32_t accent) {
        effects_.push_back(std::make_unique<PedalPanel>(p, lnf_, name, on, type, k, col(accent)));
        content_.addAndMakeVisible(*effects_.back());
    };
    effect("Clean-Up", "clean.on", nullptr, { { "clean.lowcut", "Low Cut" }, { "clean.deess", "De-Ess" }, { "clean.depop", "De-Pop" }, { "clean.breath", "Breath" }, { "clean.gate", "Gate" } }, 0xFFA7C957u);
    effect("Tune", "tune.on", nullptr, { { "tune.amount", "Amount" }, { "tune.speed", "Speed" }, { "tune.shift", "Shift" }, { "tune.formant", "Formant" } }, 0xFF5FD4D0u);
    effect("Compressor", "comp.on", nullptr, { { "comp.squash", "Squash" }, { "comp.speed", "Speed" }, { "comp.mix", "Mix" }, { "comp.level", "Level" } }, 0xFF8FB8DEu);
    effect("Drive", "drive.on", "drive.type", { { "drive.gain", "Drive" }, { "drive.tone", "Tone" }, { "drive.level", "Level" }, { "drive.mix", "Mix" } }, 0xFFE08A5Bu);
    effect("Harmony", "harmony.on", "harmony.type", { { "harmony.spread", "Spread" }, { "harmony.formant", "Formant" }, { "harmony.level", "Level" } }, 0xFFF2A7C3u);
    effect("Robot", "robot.on", "robot.type", { { "robot.pitch", "Pitch" }, { "robot.tone", "Tone" }, { "robot.smear", "Smear" }, { "robot.mix", "Mix" } }, 0xFFFF6B4Au);
    effect("Double", "double.on", "double.type", { { "double.loose", "Loose" }, { "double.width", "Width" }, { "double.level", "Level" } }, 0xFFD9DBE8u);
    effect("Small Speaker", "speaker.on", "speaker.type", { { "speaker.size", "Size" }, { "speaker.dirt", "Dirt" }, { "speaker.crush", "Crush" }, { "speaker.mix", "Mix" } }, 0xFFE0C068u);
    effect("Chop", "chop.on", "chop.type", { { "chop.rate", "Slice" }, { "chop.shape", "Shape" }, { "chop.mix", "Mix" } }, 0xFFE573B5u);
    effect("Modulation", "mod.on", "mod.type", { { "mod.rate", "Rate" }, { "mod.depth", "Depth" }, { "mod.mix", "Mix" } }, 0xFFB08BE8u);
    effect("Delay", "delay.on", "delay.mode", { { "delay.sync", "Sync" }, { "delay.time", "Time" }, { "delay.feedback", "Repeats" }, { "delay.tone", "Tone" }, { "delay.duck", "Duck" }, { "delay.mix", "Mix" } }, 0xFF5FC9A8u);
    effect("Reverb", "reverb.on", "reverb.type", { { "reverb.decay", "Decay" }, { "reverb.tone", "Tone" }, { "reverb.duck", "Duck" }, { "reverb.mix", "Mix" } }, 0xFF6FA8FFu);

    const auto song = [&](juce::ComboBox& box, juce::Label& caption, const char* id, const char* text, std::unique_ptr<juce::ComboBoxParameterAttachment>& att) {
        auto* param = p.parameterFor(id);
        box.addItemList(param->getAllValueStrings(), 1); box.setTitle(param->getName(64));
        caption.setText(text, juce::dontSendNotification); caption.setFont(juce::FontOptions(11.5f)); caption.setInterceptsMouseClicks(false, false);
        content_.addAndMakeVisible(box); content_.addAndMakeVisible(caption);
        att = std::make_unique<juce::ComboBoxParameterAttachment>(*param, box, &p.undoManager());
    };
    song(key_, keyCaption_, "song.key", "Song key", keyAtt_);
    song(scale_, scaleCaption_, "song.scale", "Scale", scaleAtt_);
    fillSounds();
    contrast_.setButtonText("High contrast");
    contrast_.onClick = [this] { lnf_.setHighContrast(contrast_.getToggleState()); sendLookAndFeelChange(); repaint(); };
    latency_.setFont(juce::FontOptions(11.0f)); latency_.setJustificationType(juce::Justification::centredRight);
    activity_.setFont(juce::FontOptions(12.0f)); activity_.setTitle("De-esser and compressor activity");
    content_.addAndMakeVisible(activity_); content_.addAndMakeVisible(contrast_); content_.addAndMakeVisible(latency_);

    layoutContent();
    showVoice(currentVoice());
    setWantsKeyboardFocus(true);
    setResizable(true, true);
    setResizeLimits(kWidth * 3 / 4, kHeight * 3 / 4, kWidth * 2, kHeight * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio(static_cast<double>(kWidth) / kHeight);
    setSize(kWidth, kHeight);
    timerCallback();
    startTimerHz(30);
}

VocalsEditor::~VocalsEditor() { setLookAndFeel(nullptr); }

// The parameter is the host-side truth; the module follows on the audio thread.
float VocalsEditor::valueOf(const std::string& id) const { auto* q = proc_.parameterFor(id); return q->convertFrom0to1(q->getValue()); }
int VocalsEditor::currentVoice() const { return juce::jlimit(0, vocalfx::kNumVoices - 1, juce::roundToInt(valueOf("voice.type"))); }

void VocalsEditor::selectVoice(int voice) {
    const int from = currentVoice();
    if (voice == from) return;
    auto& leaving = memory_[from];
    leaving = vocalfx::NightrigVocalFx::starterSettings(from);
    for (auto& [id, v] : leaving) v = valueOf(id);
    if (memory_.find(voice) == memory_.end()) memory_[voice] = vocalfx::NightrigVocalFx::starterSettings(voice);
    proc_.undoManager().beginNewTransaction(); // everything below undoes as one step
    for (const auto& [id, v] : memory_[voice]) {
        auto* q = proc_.parameterFor(id);
        q->beginChangeGesture();
        q->setValueNotifyingHost(q->convertTo0to1(v));
        q->endChangeGesture();
    }
    showVoice(voice);
}

void VocalsEditor::fillSounds() {
    for (int i = 0; i < VocalPresetData::namedResourceListSize; ++i) {
        int size = 0;
        const char* data = VocalPresetData::getNamedResource(VocalPresetData::namedResourceList[i], size);
        vocalfx::NightrigVocalFx probe;
        const std::string text(data, static_cast<size_t>(size));
        const auto r = probe.loadState(text);
        jassert(r.ok);
        if (const auto name = r.meta.find("name"); r.ok && name != r.meta.end())
            soundList_.push_back({ name->second, text, probe.params().getInt(probe.params().indexOf("voice.type")) });
    }
    std::sort(soundList_.begin(), soundList_.end(), [](const Sound& a, const Sound& b) { return std::tie(a.voice, a.name) < std::tie(b.voice, b.name); });
    int section = -1;
    for (size_t i = 0; i < soundList_.size(); ++i) {
        if (soundList_[i].voice != section) { section = soundList_[i].voice; sounds_.addSectionHeading(modelOf(section).name); }
        sounds_.addItem(soundList_[i].name, static_cast<int>(i) + 1);
    }
    sounds_.setTextWhenNothingSelected("Factory sounds");
    sounds_.setTitle("Factory sounds");
    sounds_.onChange = [this] { loadSound(sounds_.getSelectedId() - 1); };
    content_.addAndMakeVisible(sounds_);
}

void VocalsEditor::loadSound(int index) {
    if (index < 0 || index >= static_cast<int>(soundList_.size())) return;
    const auto& s = soundList_[static_cast<size_t>(index)];
    vocalfx::NightrigVocalFx sound; // key and scale belong to the song, not to the sound
    if (!sound.loadState(s.text).ok) return;
    for (const char* id : { "song.key", "song.scale" }) sound.params().set(sound.params().indexOf(id), valueOf(id));
    if (proc_.loadStateUndoable(sound.saveState())) showVoice(s.voice);
}

void VocalsEditor::showVoice(int voice) {
    shown_ = voice;
    if (const int i = sounds_.getSelectedId() - 1; i >= 0 && soundList_[static_cast<size_t>(i)].voice != voice) sounds_.setSelectedId(0, juce::dontSendNotification);
    for (int i = 0; i < vocalfx::kNumVoices; ++i) cards_[static_cast<size_t>(i)]->setToggleState(i == voice, juce::dontSendNotification);
    content_.repaint();
}

void VocalsEditor::timerCallback() {
    if (const int k = currentVoice(); k != shown_) showVoice(k); // preset, automation or undo
    const float in = vocals_.inputPeak();
    inMeter_.push(in);
    outMeter_.push(vocals_.outputPeak());
    pitch_.show(juce::roundToInt(valueOf("song.key")), juce::roundToInt(valueOf("song.scale")), valueOf("tune.on") > 0.5f, tint(shown_));
    pitch_.push(vocals_.sungNote(), vocals_.tunedNote());
    const auto minus = [](float db) { return juce::String(db < 0.05f ? 0.0 : -static_cast<double>(db), 1) + " dB"; };
    juce::String text;
    if (valueOf("clean.on") > 0.5f) text << "De-Ess " << minus(vocals_.essDb());
    if (valueOf("comp.on") > 0.5f) text << (text.isEmpty() ? "" : "   ") << "Compressor " << minus(vocals_.reductionDb());
    activity_.setText(text, juce::dontSendNotification);
    const int lat = vocals_.latencySamples();
    latency_.setText("Latency " + juce::String(lat) + " smp (" + juce::String(1000.0 * lat / juce::jmax(1.0, vocals_.sampleRate()), 1) + " ms)", juce::dontSendNotification);
}

bool VocalsEditor::keyPressed(const juce::KeyPress& k) {
    if (k == juce::KeyPress('z', juce::ModifierKeys::commandModifier, 0)) { proc_.undo(); return true; }
    if (k == juce::KeyPress('z', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier, 0)) { proc_.redo(); return true; }
    if (k == juce::KeyPress('b', juce::ModifierKeys::noModifiers, 0)) { header_.toggleBypass(); return true; }
    const int number = k.getTextCharacter() - '1'; // keys 1..8 pick a voice
    if (k.getModifiers() == juce::ModifierKeys() && number >= 0 && number < vocalfx::kNumVoices) { selectVoice(number); return true; }
    return false;
}

// ---------------------------------------------------------------------------
void VocalsEditor::paint(juce::Graphics& g) { g.fillAll(col(lnf_.palette().background)); }

void VocalsEditor::resized() {
    content_.setBounds(0, 0, kWidth, kHeight);
    content_.setTransform(juce::AffineTransform::scale(static_cast<float>(getWidth()) / kWidth, static_cast<float>(getHeight()) / kHeight));
}

void VocalsEditor::layoutContent() {
    header_.setBounds(12, 8, kWidth - 24, 34);
    for (int k = 0; k < vocalfx::kNumVoices; ++k) {
        const int left = 10 + k * 1160 / vocalfx::kNumVoices, right = 10 + (k + 1) * 1160 / vocalfx::kNumVoices;
        cards_[static_cast<size_t>(k)]->setBounds(left, 48, right - left - 1, 96);
    }
    for (int k = 0; k < vocalfx::kNumVoiceKnobs; ++k) tone_[static_cast<size_t>(k)]->setBounds(kStage.getX() + 406 + 80 * k, kStage.getY() + 30, 80, 108);
    pitch_.setBounds(kStage.getRight() - 340, kStage.getY() + 12, 328, 142);
    keyCaption_.setBounds(kStage.getX() + 290, kStage.getY() + 18, 100, 16); key_.setBounds(kStage.getX() + 290, kStage.getY() + 36, 104, 26);
    scaleCaption_.setBounds(kStage.getX() + 290, kStage.getY() + 72, 100, 16); scale_.setBounds(kStage.getX() + 290, kStage.getY() + 90, 104, 26);
    const auto row = [&](size_t first, size_t count, int y, int left, int right) {
        int knobs = 0; for (size_t i = first; i < first + count; ++i) knobs += effects_[i]->numKnobs();
        const int space = right - left - 8 * (static_cast<int>(count) - 1);
        for (size_t i = first; i < first + count; ++i) {
            const int w = space * effects_[i]->numKnobs() / knobs;
            effects_[i]->setBounds(left, y, w, kRowHeight);
            left += w + 8;
        }
    };
    row(0, 3, kRows[0], 120, 1168);
    row(3, 3, kRows[1], 12, 1168);
    row(6, 3, kRows[2], 12, 1168);
    row(9, 3, kRows[3], 12, 1060);
    inGain_->setBounds(18, kRows[0] + 20, 68, 96); inMeter_.setBounds(90, kRows[0] + 20, 12, 92);
    outGain_->setBounds(1074, kRows[3] + 20, 68, 96); outMeter_.setBounds(1146, kRows[3] + 20, 12, 92);
    sounds_.setBounds(kStage.getX() + 22, kStage.getY() + 90, 246, 26);
    activity_.setBounds(kStage.getX() + 18, kStage.getY() + 126, 300, 22);
    contrast_.setBounds(12, kHeight - 32, 122, 24);
    latency_.setBounds(kWidth - 232, kHeight - 32, 220, 22);
}

void VocalsEditor::paintStage(juce::Graphics& g, juce::Rectangle<float> r) {
    const auto& p = lnf_.palette();
    const int k = juce::jmax(0, shown_);
    const auto accent = tint(k);
    g.setGradientFill(juce::ColourGradient(col(p.surfaceRaised).brighter(0.08f), 0, r.getY(), col(p.surface).darker(0.3f), 0, r.getBottom(), false));
    g.fillRoundedRectangle(r, 12.0f);
    g.setColour(accent.withAlpha(0.65f)); g.drawRoundedRectangle(r.reduced(1.0f), 12.0f, 1.6f);
    auto text = r.reduced(24.0f, 10.0f).withWidth(250.0f).toNearestInt();
    g.setColour(accent); g.setFont(juce::FontOptions(27.0f, juce::Font::bold));
    g.drawFittedText(modelOf(k).name, text.removeFromTop(34), juce::Justification::centredLeft, 1, 0.8f);
    text.removeFromTop(4);
    g.setColour(col(p.textDim)); g.setFont(juce::FontOptions(14.0f));
    g.drawFittedText(modelOf(k).blurb, text.removeFromTop(40), juce::Justification::topLeft, 2, 1.0f);
}

void VocalsEditor::paintContent(juce::Graphics& g) {
    const auto& p = lnf_.palette();
    g.setGradientFill(juce::ColourGradient(col(p.background), 0, 0, col(p.background).darker(0.4f), 0, static_cast<float>(kHeight), false));
    g.fillAll();
    paintStage(g, kStage.toFloat());
    for (const auto& [r, title] : { std::pair<juce::Rectangle<int>, const char*>{ { 12, kRows[0], 100, kRowHeight }, "INPUT" }, { { 1068, kRows[3], 100, kRowHeight }, "OUTPUT" } }) {
        g.setColour(col(p.surface)); g.fillRoundedRectangle(r.toFloat(), ui::kCornerRadius);
        g.setColour(col(p.outline)); g.drawRoundedRectangle(r.toFloat().reduced(0.5f), ui::kCornerRadius, 1.0f);
        g.setColour(col(p.textDim)); g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        g.drawText(title, r.reduced(10, 6).removeFromTop(14), juce::Justification::centredLeft);
    }
    g.setColour(col(p.textDim)); g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    g.drawText("EFFECTS IN SIGNAL ORDER", 14, 320, 300, 16, juce::Justification::centredLeft);
}

} // namespace nightrig::juce_wrapper

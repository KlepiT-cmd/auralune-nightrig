#include "BassEditor.h"
#include "BassPresetData.h"
#include "nightrig/bass/BassNames.h"
#include "nightrig/core/State.h"
#include <algorithm>
#include <cmath>
#include <tuple>

namespace nightrig::juce_wrapper {

using juce::Colour;
static Colour col(uint32_t c) { return Colour(c); }

// Nightrig's own tint per amplifier (not the makers' colours or faceplates).
static const std::array<uint32_t, bass::kNumHeads> kTints = { 0xFFD8A657u, 0xFF8FB8DEu, 0xFF6FA8FFu, 0xFFE0C068u,
                                                             0xFF5FC9A8u, 0xFFE08A5Bu, 0xFFD9DBE8u, 0xFFD96C75u };
static const amp::HeadModel& modelOf(int head) { return bass::headModels()[static_cast<size_t>(head)]; }
static constexpr size_t kFront = 5;      // pedals in front of the amplifier
static const juce::Rectangle<int> kHead(40, 154, 960, 246), kInput(12, 408, 268, 140), kPower(286, 408, 138, 140), kCabinet(430, 408, 372, 140), kOutput(808, 408, 220, 140);
static constexpr int kFrontY = 572, kBackY = 732, kPedalHeight = 138;

HeadLook BassEditor::lookOf(int head) const {
    const auto& n = bass::kBassNames[static_cast<size_t>(head)];
    return { n.make, n.model, modelOf(head).archetype, col(kTints[static_cast<size_t>(head)]) };
}

BassEditor::BassEditor(NightrigProcessor& p)
    : juce::AudioProcessorEditor(p), proc_(p), bass_(dynamic_cast<bass::NightrigBass&>(p.module())), header_(p, lnf_, "Nightrig Bass") {
    setLookAndFeel(&lnf_);
    addAndMakeVisible(content_);
    content_.addAndMakeVisible(header_);
    header_.onScale = [this](float f) { setSize(juce::roundToInt(kWidth * f), juce::roundToInt(kHeight * f)); };

    for (int h = 0; h < bass::kNumHeads; ++h) {
        auto& c = cards_[static_cast<size_t>(h)];
        c = std::make_unique<HeadCard>(lookOf(h), lnf_);
        c->onClick = [this, h] { selectHead(h); };
        content_.addAndMakeVisible(*c);
    }
    for (int m = 0; m < amp::kMaxModes; ++m) {
        auto& b = modes_[static_cast<size_t>(m)];
        b.onClick = [this, m] { proc_.undoManager().beginNewTransaction(); setParameter("amp.mode", static_cast<float>(m)); };
        content_.addChildComponent(b);
    }
    for (int k = 0; k < amp::kNumKnobs; ++k) {
        knobs_[static_cast<size_t>(k)] = std::make_unique<CaptionedKnob>(p, bass::NightrigBass::knobId(k), "");
        content_.addChildComponent(*knobs_[static_cast<size_t>(k)]);
    }
    const auto knob = [&](std::unique_ptr<CaptionedKnob>& k, const char* id, const char* caption) {
        k = std::make_unique<CaptionedKnob>(p, id, caption);
        k->setAccessibleName(p.parameterFor(id)->getName(64));
        content_.addAndMakeVisible(*k);
    };
    knob(inGain_, "in.gain", "Trim"); knob(gate_, "gate.threshold", "Gate");
    knob(sag_, "amp.sag", "Sag"); knob(bias_, "amp.bias", "Bias");
    knob(micPos_, "cab.position", "Mic Position"); knob(micDist_, "cab.distance", "Mic Distance"); knob(room_, "cab.room", "Room");
    knob(diMix_, "di.mix", "DI Blend"); knob(lows_, "space.lows", "Dry Lows"); knob(outGain_, "out.gain", "Level");

    const auto pedal = [&](const char* name, const char* on, const char* type, std::initializer_list<PedalPanel::Knob> k, uint32_t accent) {
        pedals_.push_back(std::make_unique<PedalPanel>(p, lnf_, name, on, type, k, col(accent)));
        content_.addAndMakeVisible(*pedals_.back());
    };
    pedal("Compressor", "comp.on", nullptr, { { "comp.sustain", "Sustain" }, { "comp.level", "Level" } }, 0xFF8FB8DEu);
    pedal("Octaver", "oct.on", nullptr, { { "oct.sub", "Down" }, { "oct.up", "Up" }, { "oct.dry", "Dry" }, { "oct.tone", "Tone" } }, 0xFFA7C957u);
    pedal("Synth", "synth.on", "synth.type", { { "synth.cutoff", "Cutoff" }, { "synth.sense", "Sense" }, { "synth.reso", "Reso" }, { "synth.mix", "Mix" } }, 0xFFE573B5u);
    pedal("Envelope Filter", "filter.on", "filter.type", { { "filter.freq", "Freq" }, { "filter.sense", "Sense" }, { "filter.reso", "Reso" }, { "filter.mix", "Mix" } }, 0xFFE0C068u);
    pedal("Drive", "drive.on", "drive.type", { { "drive.gain", "Drive" }, { "drive.tone", "Tone" }, { "drive.level", "Level" }, { "drive.blend", "Blend" }, { "drive.lows", "Clean Lows" } }, 0xFFE08A5Bu);
    pedal("Chop", "chop.on", "chop.type", { { "chop.rate", "Slice" }, { "chop.shape", "Shape" }, { "chop.mix", "Mix" } }, 0xFFFF6B4Au);
    pedal("Modulation", "mod.on", "mod.type", { { "mod.rate", "Rate" }, { "mod.depth", "Depth" }, { "mod.mix", "Mix" } }, 0xFFB08BE8u);
    pedal("Delay", "delay.on", "delay.mode", { { "delay.sync", "Sync" }, { "delay.time", "Time" }, { "delay.feedback", "Repeats" }, { "delay.tone", "Tone" }, { "delay.mix", "Mix" } }, 0xFF5FC9A8u);
    pedal("Reverb", "reverb.on", "reverb.type", { { "reverb.decay", "Decay" }, { "reverb.tone", "Tone" }, { "reverb.mix", "Mix" } }, 0xFF6FA8FFu);

    const auto combo = [&](juce::ComboBox& cb, const char* id) {
        auto* param = proc_.parameterFor(id);
        cb.addItemList(param->getAllValueStrings(), 1);
        cb.setTitle(param->getName(64));
        content_.addAndMakeVisible(cb);
        comboAtts_.push_back(std::make_unique<juce::ComboBoxParameterAttachment>(*param, cb, &proc_.undoManager()));
    };
    combo(source_, "in.source"); combo(cab_, "cab.type"); combo(mic_, "cab.mic");
    const auto toggle = [&](juce::ToggleButton& b, const char* id) {
        b.setTitle(proc_.parameterFor(id)->getName(64));
        content_.addAndMakeVisible(b);
        buttonAtts_.push_back(std::make_unique<juce::ButtonParameterAttachment>(*proc_.parameterFor(id), b, &proc_.undoManager()));
    };
    toggle(bright_, "amp.bright"); toggle(deep_, "amp.deep"); toggle(cabOn_, "cab.on");
    cabOn_.setButtonText("On");

    fillSounds();
    contrast_.setButtonText("High contrast");
    contrast_.onClick = [this] { lnf_.setHighContrast(contrast_.getToggleState()); sendLookAndFeelChange(); repaint(); };
    loadIr_.setTitle("Load your own cabinet impulse response"); loadIr_.onClick = [this] { loadIr(); };
    irName_.setFont(juce::FontOptions(11.0f)); irName_.setMinimumHorizontalScale(0.7f);
    latency_.setFont(juce::FontOptions(11.0f)); latency_.setJustificationType(juce::Justification::centredRight);
    note_.setFont(juce::FontOptions(12.0f)); note_.setTitle("Note heard by octaver and synth");
    for (auto* c : std::initializer_list<juce::Component*>{ &contrast_, &loadIr_, &irName_, &latency_, &note_, &inMeter_, &outMeter_ }) content_.addAndMakeVisible(c);

    layoutContent();
    showHead(currentHead());
    setWantsKeyboardFocus(true);
    setResizable(true, true);
    setResizeLimits(kWidth * 3 / 4, kHeight * 3 / 4, kWidth * 2, kHeight * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio(static_cast<double>(kWidth) / kHeight);
    setSize(kWidth, kHeight);
    timerCallback();
    startTimerHz(30);
}

BassEditor::~BassEditor() { setLookAndFeel(nullptr); }

// The parameter is the host-side truth; the module follows on the audio thread.
float BassEditor::valueOf(const std::string& id) const { auto* q = proc_.parameterFor(id); return q->convertFrom0to1(q->getValue()); }
int BassEditor::currentHead() const { return juce::jlimit(0, bass::kNumHeads - 1, juce::roundToInt(valueOf("amp.head"))); }

void BassEditor::setParameter(const char* id, float value) {
    auto* q = proc_.parameterFor(id);
    q->beginChangeGesture();
    q->setValueNotifyingHost(q->convertTo0to1(value));
    q->endChangeGesture();
}

void BassEditor::selectHead(int head) {
    const int from = currentHead();
    if (head == from) return;
    PanelMemory now;
    for (int k = 0; k < amp::kNumKnobs; ++k) now.knobs[static_cast<size_t>(k)] = valueOf(bass::NightrigBass::knobId(k));
    now.bright = valueOf("amp.bright") > 0.5f;
    now.deep = valueOf("amp.deep") > 0.5f;
    now.mode = juce::roundToInt(valueOf("amp.mode"));
    panels_[static_cast<size_t>(from)] = now;

    auto& target = panels_[static_cast<size_t>(head)];
    if (!target) target = PanelMemory{ modelOf(head).defaults, false, false, modelOf(head).startMode };
    proc_.undoManager().beginNewTransaction(); // everything below undoes as one step
    setParameter("amp.head", static_cast<float>(head));
    setParameter("amp.mode", static_cast<float>(target->mode));
    setParameter("amp.bright", target->bright ? 1.0f : 0.0f);
    setParameter("amp.deep", target->deep ? 1.0f : 0.0f);
    for (int k = 0; k < amp::kNumKnobs; ++k) setParameter(bass::NightrigBass::knobId(k), target->knobs[static_cast<size_t>(k)]);
    showHead(head);
}

void BassEditor::showHead(int head) {
    // Panel order, left to right: the slots of amp::Knob sorted from low to high.
    static constexpr int kOrder[] = { amp::Gain, amp::Gain2, amp::Bass, amp::Mid, amp::Cut, amp::Presence, amp::Treble, amp::Depth, amp::Master };
    const auto& h = modelOf(head);
    const bool presence = h.bands[0].knob < 0; // a tone stack with presence: that knob comes last
    shownHead_ = head;
    if (const int i = sounds_.getSelectedId() - 1; i >= 0 && soundList_[static_cast<size_t>(i)].head != head) sounds_.setSelectedId(0, juce::dontSendNotification);
    for (int i = 0; i < bass::kNumHeads; ++i) cards_[static_cast<size_t>(i)]->setToggleState(i == head, juce::dontSendNotification);
    int count = 0;
    for (auto* l : h.labels) count += l != nullptr ? 1 : 0;
    auto row = juce::Rectangle<int>(200, kHead.getY() + 124, 690, 96);
    const int w = juce::jmin(100, row.getWidth() / juce::jmax(1, count));
    row = row.withSizeKeepingCentre(w * count, row.getHeight());
    const auto place = [&](int k) {
        auto& knob = *knobs_[static_cast<size_t>(k)];
        const char* label = h.labels[static_cast<size_t>(k)];
        knob.setVisible(label != nullptr);
        if (label == nullptr) return;
        knob.setCaption(label);
        knob.setBounds(row.removeFromLeft(w));
    };
    for (int k : kOrder) if (!(presence && k == amp::Presence)) place(k);
    if (presence) place(amp::Presence);
    const auto toggle = [](juce::ToggleButton& b, const char* label) { b.setVisible(label != nullptr); if (label != nullptr) b.setButtonText(label); };
    toggle(bright_, h.brightLabel); toggle(deep_, h.deepLabel);
    sag_->setEnabled(!h.power.solid); bias_->setEnabled(!h.power.solid);
    const int modes = h.numModes();
    for (int m = 0; m < amp::kMaxModes; ++m) {
        auto& b = modes_[static_cast<size_t>(m)];
        b.setVisible(m < modes);
        if (m < modes) b.setButtonText(h.modes[static_cast<size_t>(m)].name);
        b.setBounds(70, kHead.getY() + 128 + m * 29, 112, 26);
    }
    shownMode_ = -1;
    content_.repaint();
}

void BassEditor::fillSounds() {
    for (int i = 0; i < BassPresetData::namedResourceListSize; ++i) {
        int size = 0;
        const char* data = BassPresetData::getNamedResource(BassPresetData::namedResourceList[i], size);
        bass::NightrigBass probe;
        const std::string text(data, static_cast<size_t>(size));
        const auto r = probe.loadState(text);
        jassert(r.ok);
        if (const auto name = r.meta.find("name"); r.ok && name != r.meta.end())
            soundList_.push_back({ name->second, text, probe.params().getInt(probe.params().indexOf("amp.head")) });
    }
    std::sort(soundList_.begin(), soundList_.end(), [](const Sound& a, const Sound& b) { return std::tie(a.head, a.name) < std::tie(b.head, b.name); });
    int section = -1;
    for (size_t i = 0; i < soundList_.size(); ++i) {
        if (soundList_[i].head != section) {
            section = soundList_[i].head;
            const auto look = lookOf(section);
            sounds_.addSectionHeading(juce::String(look.make) + " " + look.model);
        }
        sounds_.addItem(soundList_[i].name, static_cast<int>(i) + 1);
    }
    sounds_.setTextWhenNothingSelected("Factory sounds");
    sounds_.setTitle("Factory sounds");
    sounds_.onChange = [this] { loadSound(sounds_.getSelectedId() - 1); };
    content_.addAndMakeVisible(sounds_);
}

void BassEditor::loadSound(int index) {
    if (index < 0 || index >= static_cast<int>(soundList_.size())) return;
    const auto& s = soundList_[static_cast<size_t>(index)];
    if (proc_.loadStateUndoable(s.text)) showHead(s.head);
}

void BassEditor::loadIr() {
    chooser_ = std::make_unique<juce::FileChooser>("Load cabinet impulse response", proc_.irFile(), "*.wav;*.aif;*.aiff;*.flac");
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this](const juce::FileChooser& fc) {
        const auto f = fc.getResult();
        if (f.existsAsFile() && !proc_.loadIrUndoable(f))
            juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Nightrig Bass",
                                                   "Could not read " + f.getFileName() + ". The current cabinet stays loaded.");
    });
}

static juce::String noteName(double hz) {
    if (hz < 20.0) return "-";
    return juce::MidiMessage::getMidiNoteName(juce::roundToInt(69.0 + 12.0 * std::log2(hz / 440.0)), true, true, 4); // middle C = C4
}

void BassEditor::timerCallback() {
    const int head = currentHead();
    if (head != shownHead_) showHead(head); // preset, automation or undo
    const int mode = juce::jmin(juce::roundToInt(valueOf("amp.mode")), modelOf(head).numModes() - 1);
    if (mode != shownMode_) {
        shownMode_ = mode;
        for (int m = 0; m < amp::kMaxModes; ++m) modes_[static_cast<size_t>(m)].setToggleState(m == mode, juce::dontSendNotification);
    }
    const float in = bass_.inputPeak();
    inMeter_.push(in);
    outMeter_.push(bass_.outputPeak());
    const float target = juce::jlimit(0.0f, 1.0f, (juce::Decibels::gainToDecibels(in, -60.0f) + 50.0f) / 45.0f);
    const float previous = drive_;
    drive_ += (target > drive_ ? 0.5f : 0.08f) * (target - drive_);
    if (std::fabs(drive_ - previous) > 0.004f) content_.repaint(kHead.withHeight(126));

    const bool follows = valueOf("oct.on") > 0.5f || valueOf("synth.on") > 0.5f;
    note_.setText(follows ? "Note heard: " + noteName(bass_.noteHz()) : juce::String(), juce::dontSendNotification);
    const int lat = bass_.latencySamples();
    latency_.setText("Latency " + juce::String(lat) + " smp (" + juce::String(1000.0 * lat / juce::jmax(1.0, bass_.sampleRate()), 1) + " ms)", juce::dontSendNotification);
    const int cab = juce::roundToInt(valueOf("cab.type"));
    const bool user = cab == bass::NightrigBass::kCabUser; // the IR already contains mic and room
    juce::String info;
    if (user) info = proc_.irFile() == juce::File() ? "No IR loaded: direct sound" : (proc_.irLoaded() ? "" : "Missing: ") + proc_.irFile().getFileName();
    else if (cab == bass::NightrigBass::kCabMatched) info = bass::cabinets()[static_cast<size_t>(modelOf(head).cabinet)].name;
    irName_.setText(info, juce::dontSendNotification);
    mic_.setEnabled(!user); micPos_->setEnabled(!user); micDist_->setEnabled(!user); room_->setEnabled(!user);
}

bool BassEditor::keyPressed(const juce::KeyPress& k) {
    if (k == juce::KeyPress('z', juce::ModifierKeys::commandModifier, 0)) { proc_.undo(); return true; }
    if (k == juce::KeyPress('z', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier, 0)) { proc_.redo(); return true; }
    if (k == juce::KeyPress('b', juce::ModifierKeys::noModifiers, 0)) { header_.toggleBypass(); return true; }
    const int number = k.getTextCharacter() - '1'; // keys 1..8 pick an amplifier
    if (k.getModifiers() == juce::ModifierKeys() && number >= 0 && number < bass::kNumHeads) { selectHead(number); return true; }
    return false;
}

// ---------------------------------------------------------------------------
void BassEditor::paint(juce::Graphics& g) { g.fillAll(col(lnf_.palette().background)); }

void BassEditor::resized() {
    content_.setBounds(0, 0, kWidth, kHeight);
    content_.setTransform(juce::AffineTransform::scale(static_cast<float>(getWidth()) / kWidth, static_cast<float>(getHeight()) / kHeight));
}

void BassEditor::layoutContent() {
    header_.setBounds(12, 8, kWidth - 24, 34);
    for (int h = 0; h < bass::kNumHeads; ++h)
        cards_[static_cast<size_t>(h)]->setBounds(10 + h * 1020 / bass::kNumHeads, 50, 1020 / bass::kNumHeads - 1, 100);
    sounds_.setBounds(470, kHead.getY() + 56, 236, 26);
    bright_.setBounds(884, kHead.getY() + 138, 96, 26); deep_.setBounds(884, kHead.getY() + 170, 96, 26);

    const int top = kInput.getY() + 26, height = 102;
    source_.setBounds(kInput.getX() + 8, top, 118, 24); inGain_->setBounds(kInput.getX() + 126, top - 4, 60, height); gate_->setBounds(kInput.getX() + 186, top - 4, 60, height);
    inMeter_.setBounds(kInput.getRight() - 20, top, 11, height - 8);
    sag_->setBounds(kPower.getX() + 4, top - 4, 65, height); bias_->setBounds(kPower.getX() + 69, top - 4, 65, height);
    const int c = kCabinet.getX() + 10;
    cab_.setBounds(c, top, 176, 24); irName_.setBounds(c - 2, top + 24, 180, 16);
    mic_.setBounds(c, top + 43, 108, 24); cabOn_.setBounds(c + 116, top + 43, 60, 24); loadIr_.setBounds(c, top + 72, 108, 24);
    micPos_->setBounds(c + 180, top - 4, 62, height); micDist_->setBounds(c + 242, top - 4, 62, height); room_->setBounds(c + 304, top - 4, 54, height);
    diMix_->setBounds(kOutput.getX() + 6, top - 4, 64, height); lows_->setBounds(kOutput.getX() + 70, top - 4, 64, height); outGain_->setBounds(kOutput.getX() + 134, top - 4, 62, height);
    outMeter_.setBounds(kOutput.getRight() - 20, top, 11, height - 8);

    const auto row = [&](size_t first, size_t end, int y) {
        int knobs = 0; for (size_t i = first; i < end; ++i) knobs += pedals_[i]->numKnobs();
        const int space = kWidth - 24 - 7 * (static_cast<int>(end - first) - 1);
        int x = 12;
        for (size_t i = first; i < end; ++i) {
            const int w = space * pedals_[i]->numKnobs() / knobs;
            pedals_[i]->setBounds(x, y, w, kPedalHeight);
            x += w + 7;
        }
    };
    row(0, kFront, kFrontY);
    row(kFront, pedals_.size(), kBackY);
    contrast_.setBounds(12, kHeight - 30, 122, 24);
    note_.setBounds(150, kHeight - 30, 200, 24);
    latency_.setBounds(kWidth - 232, kHeight - 30, 220, 22);
}

void BassEditor::paintContent(juce::Graphics& g) {
    const auto& p = lnf_.palette();
    g.setGradientFill(juce::ColourGradient(col(p.background), 0, 0, col(p.background).darker(0.4f), 0, static_cast<float>(kHeight), false));
    g.fillAll();
    const int head = juce::jmax(0, shownHead_);
    paintAmpHead(g, lnf_, kHead.toFloat(), lookOf(head), drive_, 86.0f, !modelOf(head).power.solid);
    for (const auto& [r, title] : { std::pair<juce::Rectangle<int>, const char*>{ kInput, "INPUT" }, { kPower, "TUBE POWER AMP" }, { kCabinet, "CABINET" }, { kOutput, "OUTPUT" } }) {
        g.setColour(col(p.surface)); g.fillRoundedRectangle(r.toFloat(), ui::kCornerRadius);
        g.setColour(col(p.outline)); g.drawRoundedRectangle(r.toFloat().reduced(0.5f), ui::kCornerRadius, 1.0f);
        g.setColour(col(p.textDim)); g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        g.drawText(title, r.reduced(12, 6).removeFromTop(14), juce::Justification::centredLeft);
    }
    g.setColour(col(p.textDim)); g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    g.drawText("PEDALS BEFORE THE AMP", 14, kFrontY - 19, 300, 16, juce::Justification::centredLeft);
    g.drawText("EFFECTS AFTER THE CABINET AND DI", 14, kBackY - 19, 400, 16, juce::Justification::centredLeft);
}

} // namespace nightrig::juce_wrapper

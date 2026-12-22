#include "AmpEditor.h"
#include "BinaryData.h"
#include "nightrig/amp/HeadNames.h"
#include "nightrig/core/Version.h"

namespace nightrig::juce_wrapper {

using juce::Colour;
static Colour col(uint32_t c) { return Colour(c); }

// Nightrig's own tint per amplifier (not the makers' colours or faceplates).
static const std::array<uint32_t, amp::kNumHeads> kTints = { 0xFFD8A657u, 0xFF8FB8DEu, 0xFF5FC9A8u, 0xFFE0C068u,
                                                            0xFFE08A5Bu, 0xFFD96C75u, 0xFFB08BE8u, 0xFF6FA8FFu };
static Colour tint(int head) { return col(kTints[static_cast<size_t>(head)]); }
static const amp::HeadModel& modelOf(int head) { return amp::headModels()[static_cast<size_t>(head)]; }

// ---------------------------------------------------------------------------
HeadCard::HeadCard(int head, ui::NightrigLookAndFeel& lnf) : juce::Button("head"), head_(head), lnf_(lnf) {
    const auto& n = amp::kHeadNames[static_cast<size_t>(head)];
    setTitle(juce::String(n.make) + " " + n.model);
    setDescription(modelOf(head).archetype);
    setClickingTogglesState(false);
}

void HeadCard::paintButton(juce::Graphics& g, bool highlighted, bool down) {
    const auto& p = lnf_.palette();
    const auto& n = amp::kHeadNames[static_cast<size_t>(head_)];
    const bool on = getToggleState();
    auto r = getLocalBounds().toFloat().reduced(2.0f);
    g.setColour(col(on ? p.surfaceRaised : p.surface).brighter(down ? 0.15f : highlighted ? 0.08f : 0.0f));
    g.fillRoundedRectangle(r, ui::kCornerRadius);
    if (on) {
        g.setGradientFill(juce::ColourGradient(tint(head_).withAlpha(0.30f), r.getX(), r.getY(), tint(head_).withAlpha(0.0f), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle(r, ui::kCornerRadius);
    }
    const bool focus = hasKeyboardFocus(true);
    g.setColour(focus ? col(p.teal) : on ? tint(head_) : col(p.outline));
    g.drawRoundedRectangle(r, ui::kCornerRadius, focus || on ? 2.0f : 1.0f);

    auto t = getLocalBounds().reduced(9, 9);
    g.setColour(on ? tint(head_) : col(p.text));
    g.setFont(juce::FontOptions(16.0f, juce::Font::bold));
    g.drawFittedText(n.make, t.removeFromTop(19), juce::Justification::centredLeft, 1, 0.8f);
    g.setColour(col(p.text));
    g.setFont(juce::FontOptions(12.5f));
    g.drawFittedText(n.model, t.removeFromTop(30), juce::Justification::topLeft, 2, 0.9f);
    g.setColour(col(p.textDim));
    g.setFont(juce::FontOptions(10.5f));
    g.drawFittedText(modelOf(head_).archetype, t, juce::Justification::bottomLeft, 2, 0.8f);
}

// ---------------------------------------------------------------------------
CaptionedKnob::CaptionedKnob(NightrigProcessor& p, const std::string& id, const juce::String& caption) {
    auto* param = p.parameterFor(id);
    slider_.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider_.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 74, 16);
    slider_.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider_.setWantsKeyboardFocus(true);
    caption_.setJustificationType(juce::Justification::centred);
    caption_.setFont(juce::FontOptions(11.5f));
    caption_.setMinimumHorizontalScale(0.7f);
    caption_.setInterceptsMouseClicks(false, false);
    addAndMakeVisible(caption_);
    addAndMakeVisible(slider_);
    attachment_ = std::make_unique<juce::SliderParameterAttachment>(*param, slider_, &p.undoManager());
    slider_.setDoubleClickReturnValue(true, param->convertFrom0to1(param->getDefaultValue()));
    setCaption(caption);
}

void CaptionedKnob::setCaption(const juce::String& text) { caption_.setText(text, juce::dontSendNotification); slider_.setTitle(text); }

void CaptionedKnob::resized() {
    auto r = getLocalBounds();
    caption_.setBounds(r.removeFromTop(16));
    slider_.setBounds(r);
}

// ---------------------------------------------------------------------------
PedalPanel::PedalPanel(NightrigProcessor& p, ui::NightrigLookAndFeel& lnf, const juce::String& name, const char* onId, const char* typeId,
                       std::initializer_list<Knob> knobs, juce::Colour accent) : lnf_(lnf), accent_(accent) {
    on_.setButtonText(name); on_.setTitle(name + " on");
    addAndMakeVisible(on_);
    onAtt_ = std::make_unique<juce::ButtonParameterAttachment>(*p.parameterFor(onId), on_, &p.undoManager());
    on_.onStateChange = [this] { repaint(); };
    if (typeId != nullptr) {
        auto* param = p.parameterFor(typeId);
        type_.addItemList(param->getAllValueStrings(), 1);
        type_.setTitle(param->getName(64));
        addAndMakeVisible(type_);
        typeAtt_ = std::make_unique<juce::ComboBoxParameterAttachment>(*param, type_, &p.undoManager());
    }
    for (const auto& k : knobs) {
        knobs_.push_back(std::make_unique<CaptionedKnob>(p, k.id, k.caption));
        knobs_.back()->setAccessibleName(p.parameterFor(k.id)->getName(64));
        addAndMakeVisible(*knobs_.back());
    }
}

void PedalPanel::paint(juce::Graphics& g) {
    const auto& p = lnf_.palette();
    const bool on = on_.getToggleState();
    const auto r = getLocalBounds().toFloat().reduced(1.0f);
    g.setColour(col(p.surface)); g.fillRoundedRectangle(r, ui::kCornerRadius);
    if (on) {
        g.setGradientFill(juce::ColourGradient(accent_.withAlpha(0.28f), 0.0f, r.getY(), accent_.withAlpha(0.03f), 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle(r, ui::kCornerRadius);
    }
    g.setColour(on ? accent_ : col(p.outline)); g.drawRoundedRectangle(r, ui::kCornerRadius, on ? 1.6f : 1.0f);
}

void PedalPanel::resized() {
    auto r = getLocalBounds().reduced(5, 5);
    on_.setBounds(r.removeFromTop(24));
    auto selector = r.removeFromTop(26);
    if (type_.isVisible()) type_.setBounds(selector.reduced(3, 1));
    r.removeFromTop(2);
    const int w = r.getWidth() / juce::jmax(1, numKnobs());
    for (auto& k : knobs_) k->setBounds(r.removeFromLeft(w));
}

// ---------------------------------------------------------------------------
void LevelMeter::push(float peak) {
    const float db = juce::Decibels::gainToDecibels(peak, -90.0f);
    levelDb_ = juce::jmax(db, levelDb_ - 2.5f);
    if (db >= holdDb_) { holdDb_ = db; holdTicks_ = 30; }
    else if (--holdTicks_ < 0) holdDb_ = juce::jmax(levelDb_, holdDb_ - 1.5f);
    repaint();
}

void LevelMeter::paint(juce::Graphics& g) {
    const auto& p = lnf_.palette();
    auto r = getLocalBounds().toFloat();
    auto y = [&r](float db) { return r.getBottom() - r.getHeight() * juce::jlimit(0.0f, 1.0f, (db + 60.0f) / 60.0f); };
    g.setColour(col(p.background)); g.fillRoundedRectangle(r, 3.0f);
    juce::ColourGradient grad(col(p.violet), 0, r.getBottom(), col(p.warning), 0, r.getY(), false);
    grad.addColour(0.75, col(p.teal)); grad.addColour(0.93, col(p.amber));
    g.setGradientFill(grad);
    g.fillRect(r.withTop(y(levelDb_)).reduced(1.0f, 0.0f));
    g.setColour(holdDb_ > -0.3f ? col(p.warning) : col(p.text));
    if (holdDb_ > -60.0f) g.fillRect(r.withTop(y(holdDb_)).withHeight(1.5f));
    g.setColour(col(p.outline)); g.drawRoundedRectangle(r.reduced(0.5f), 3.0f, 1.0f);
}

// ---------------------------------------------------------------------------
AmpEditor::AmpEditor(NightrigProcessor& p)
    : juce::AudioProcessorEditor(p), proc_(p), amp_(dynamic_cast<amp::NightrigAmp&>(p.module())) {
    setLookAndFeel(&lnf_);
    int size = 0;
    if (const auto* d = BinaryData::getNamedResource("auralunenightrigicon128_png", size)) logo_ = juce::ImageCache::getFromMemory(d, size);
    addAndMakeVisible(content_);

    for (int h = 0; h < amp::kNumHeads; ++h) {
        auto& c = cards_[static_cast<size_t>(h)];
        c = std::make_unique<HeadCard>(h, lnf_);
        c->onClick = [this, h] { selectHead(h); };
        content_.addAndMakeVisible(*c);
    }
    for (int m = 0; m < amp::kMaxModes; ++m) {
        auto& b = modes_[static_cast<size_t>(m)];
        b.onClick = [this, m] { proc_.undoManager().beginNewTransaction(); setParameter("amp.mode", static_cast<float>(m)); };
        content_.addChildComponent(b);
    }
    for (int k = 0; k < amp::kNumKnobs; ++k) {
        knobs_[static_cast<size_t>(k)] = std::make_unique<CaptionedKnob>(p, amp::NightrigAmp::knobId(k), "");
        content_.addChildComponent(*knobs_[static_cast<size_t>(k)]);
    }
    const auto knob = [&](std::unique_ptr<CaptionedKnob>& k, const char* id, const char* caption) {
        k = std::make_unique<CaptionedKnob>(p, id, caption);
        content_.addAndMakeVisible(*k);
    };
    knob(inGain_, "in.gain", "Trim"); knob(gate_, "gate.threshold", "Gate");
    knob(sag_, "amp.sag", "Sag"); knob(bias_, "amp.bias", "Bias");
    knob(micPos_, "cab.position", "Mic Position"); knob(micDist_, "cab.distance", "Mic Distance"); knob(room_, "cab.room", "Room");
    knob(outGain_, "out.gain", "Level");

    const auto pedal = [&](const char* name, const char* on, const char* type, std::initializer_list<PedalPanel::Knob> k, uint32_t accent) {
        pedals_.push_back(std::make_unique<PedalPanel>(p, lnf_, name, on, type, k, col(accent)));
        content_.addAndMakeVisible(*pedals_.back());
    };
    pedal("Compressor", "comp.on", nullptr, { { "comp.sustain", "Sustain" }, { "comp.level", "Level" } }, 0xFF8FB8DEu);
    pedal("Wah", "wah.on", "wah.mode", { { "wah.position", "Position" }, { "wah.sense", "Sense" } }, 0xFFE0C068u);
    pedal("Drive", "drive.on", "drive.type", { { "drive.gain", "Drive" }, { "drive.tone", "Tone" }, { "drive.level", "Level" } }, 0xFFE08A5Bu);
    pedal("Modulation", "mod.on", "mod.type", { { "mod.rate", "Rate" }, { "mod.depth", "Depth" }, { "mod.mix", "Mix" } }, 0xFFB08BE8u);
    pedal("Delay", "delay.on", "delay.mode", { { "delay.time", "Time" }, { "delay.feedback", "Repeats" }, { "delay.tone", "Tone" }, { "delay.mix", "Mix" } }, 0xFF5FC9A8u);
    pedal("Reverb", "reverb.on", "reverb.type", { { "reverb.decay", "Decay" }, { "reverb.tone", "Tone" }, { "reverb.mix", "Mix" } }, 0xFF6FA8FFu);

    addCombo(source_, "in.source"); addCombo(quality_, "quality"); addCombo(cab_, "cab.type"); addCombo(mic_, "cab.mic");
    addToggle(bright_, "amp.bright", "Bright"); addToggle(cabOn_, "cab.on", "On");
    addToggle(bypass_, "bypass", "Bypass"); addToggle(delta_, "delta", "Delta"); addToggle(match_, "match", "Match");

    contrast_.setButtonText("High contrast");
    contrast_.onClick = [this] { lnf_.setHighContrast(contrast_.getToggleState()); sendLookAndFeelChange(); repaint(); };
    scale_.addItemList({ "75%", "100%", "125%", "150%", "200%" }, 1);
    scale_.setSelectedId(2, juce::dontSendNotification);
    scale_.setTitle("UI scale");
    scale_.onChange = [this] {
        const float s[] = { 0.75f, 1.0f, 1.25f, 1.5f, 2.0f };
        const float f = s[juce::jlimit(0, 4, scale_.getSelectedItemIndex())];
        setSize(juce::roundToInt(kWidth * f), juce::roundToInt(kHeight * f));
    };
    stateA_ = p.saveStateText();
    ab_.setTitle("A/B compare"); ab_.onClick = [this] { toggleAB(); };
    undo_.onClick = [this] { proc_.undo(); };
    redo_.onClick = [this] { proc_.redo(); };
    save_.onClick = [this] { savePreset(); };
    load_.onClick = [this] { loadPreset(); };
    loadIr_.setTitle("Load your own cabinet impulse response"); loadIr_.onClick = [this] { loadIr(); };
    for (auto* b : { &ab_, &undo_, &redo_, &save_, &load_, &loadIr_ }) content_.addAndMakeVisible(*b);
    irName_.setFont(juce::FontOptions(11.0f)); irName_.setMinimumHorizontalScale(0.7f);
    latency_.setFont(juce::FontOptions(11.0f)); latency_.setJustificationType(juce::Justification::centredRight);
    content_.addAndMakeVisible(contrast_); content_.addAndMakeVisible(scale_);
    content_.addAndMakeVisible(irName_); content_.addAndMakeVisible(latency_);
    content_.addAndMakeVisible(inMeter_); content_.addAndMakeVisible(outMeter_);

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

AmpEditor::~AmpEditor() { setLookAndFeel(nullptr); }

void AmpEditor::addCombo(juce::ComboBox& cb, const char* id) {
    auto* param = proc_.parameterFor(id);
    cb.addItemList(param->getAllValueStrings(), 1);
    cb.setTitle(param->getName(64));
    content_.addAndMakeVisible(cb);
    comboAtts_.push_back(std::make_unique<juce::ComboBoxParameterAttachment>(*param, cb, &proc_.undoManager()));
}

void AmpEditor::addToggle(juce::ToggleButton& b, const char* id, const juce::String& text) {
    b.setButtonText(text); b.setTitle(proc_.parameterFor(id)->getName(64));
    content_.addAndMakeVisible(b);
    buttonAtts_.push_back(std::make_unique<juce::ButtonParameterAttachment>(*proc_.parameterFor(id), b, &proc_.undoManager()));
}

// The parameter is the host-side truth; the module follows on the audio thread.
static float valueOf(NightrigProcessor& p, const std::string& id) { auto* q = p.parameterFor(id); return q->convertFrom0to1(q->getValue()); }

int AmpEditor::currentHead() const { return juce::jlimit(0, amp::kNumHeads - 1, juce::roundToInt(valueOf(proc_, "amp.head"))); }

void AmpEditor::setParameter(const char* id, float value) {
    auto* q = proc_.parameterFor(id);
    q->beginChangeGesture();
    q->setValueNotifyingHost(q->convertTo0to1(value));
    q->endChangeGesture();
}

void AmpEditor::selectHead(int head) {
    const int from = currentHead();
    if (head == from) return;
    PanelMemory now;
    for (int k = 0; k < amp::kNumKnobs; ++k) now.knobs[static_cast<size_t>(k)] = valueOf(proc_, amp::NightrigAmp::knobId(k));
    now.bright = valueOf(proc_, "amp.bright") > 0.5f;
    now.mode = juce::roundToInt(valueOf(proc_, "amp.mode"));
    panels_[static_cast<size_t>(from)] = now;

    auto& target = panels_[static_cast<size_t>(head)];
    if (!target) target = PanelMemory{ modelOf(head).defaults, false, modelOf(head).startMode };
    proc_.undoManager().beginNewTransaction(); // everything below undoes as one step
    setParameter("amp.head", static_cast<float>(head));
    setParameter("amp.mode", static_cast<float>(target->mode));
    setParameter("amp.bright", target->bright ? 1.0f : 0.0f);
    for (int k = 0; k < amp::kNumKnobs; ++k) setParameter(amp::NightrigAmp::knobId(k), target->knobs[static_cast<size_t>(k)]);
    showHead(head);
}

void AmpEditor::showHead(int head) {
    const auto& h = modelOf(head);
    shownHead_ = head;
    for (int i = 0; i < amp::kNumHeads; ++i) cards_[static_cast<size_t>(i)]->setToggleState(i == head, juce::dontSendNotification);
    int count = 0;
    for (auto* l : h.labels) count += l != nullptr ? 1 : 0;
    auto row = juce::Rectangle<int>(200, 326, 700, 92);
    const int w = juce::jmin(100, row.getWidth() / juce::jmax(1, count));
    row = row.withSizeKeepingCentre(w * count, row.getHeight());
    for (int k = 0; k < amp::kNumKnobs; ++k) {
        auto& knob = *knobs_[static_cast<size_t>(k)];
        const char* label = h.labels[static_cast<size_t>(k)];
        knob.setVisible(label != nullptr);
        if (label == nullptr) continue;
        knob.setCaption(label);
        knob.setBounds(row.removeFromLeft(w));
    }
    bright_.setVisible(h.brightLabel != nullptr);
    const int modes = h.numModes();
    for (int m = 0; m < amp::kMaxModes; ++m) {
        auto& b = modes_[static_cast<size_t>(m)];
        b.setVisible(m < modes);
        if (m < modes) b.setButtonText(h.modes[static_cast<size_t>(m)].name);
        b.setBounds(70, 332 + m * 29, 112, 26);
    }
    shownMode_ = -1;
    content_.repaint();
}

void AmpEditor::timerCallback() {
    const int head = currentHead();
    if (head != shownHead_) showHead(head); // preset, automation or undo
    const int mode = juce::jmin(juce::roundToInt(valueOf(proc_, "amp.mode")), modelOf(head).numModes() - 1);
    if (mode != shownMode_) {
        shownMode_ = mode;
        for (int m = 0; m < amp::kMaxModes; ++m) modes_[static_cast<size_t>(m)].setToggleState(m == mode, juce::dontSendNotification);
    }
    const float in = amp_.inputPeak();
    inMeter_.push(in);
    outMeter_.push(amp_.outputPeak());
    const float target = juce::jlimit(0.0f, 1.0f, (juce::Decibels::gainToDecibels(in, -60.0f) + 50.0f) / 45.0f);
    const float previous = drive_;
    drive_ += (target > drive_ ? 0.5f : 0.08f) * (target - drive_);
    if (std::fabs(drive_ - previous) > 0.004f) content_.repaint(50, 160, 940, 166);

    const int lat = amp_.latencySamples();
    latency_.setText("Latency " + juce::String(lat) + " smp (" + juce::String(1000.0 * lat / juce::jmax(1.0, amp_.sampleRate()), 1) + " ms)", juce::dontSendNotification);
    const int cab = juce::roundToInt(valueOf(proc_, "cab.type"));
    juce::String info;
    if (cab == amp::NightrigAmp::kCabUser)
        info = proc_.irFile() == juce::File() ? "No IR loaded: direct sound" : (proc_.irLoaded() ? "" : "Missing: ") + proc_.irFile().getFileName();
    else if (cab == amp::NightrigAmp::kCabMatched) info = amp::cabSpec(modelOf(head).cabinet).name;
    irName_.setText(info, juce::dontSendNotification);
    const bool user = cab == amp::NightrigAmp::kCabUser; // the IR already contains mic and room
    mic_.setEnabled(!user); micPos_->setEnabled(!user); micDist_->setEnabled(!user); room_->setEnabled(!user);
}

void AmpEditor::toggleAB() {
    if (onB_) { stateB_ = proc_.saveStateText(); proc_.loadStateText(stateA_); }
    else { stateA_ = proc_.saveStateText(); if (!stateB_.empty()) proc_.loadStateText(stateB_); }
    onB_ = !onB_;
    proc_.discardHistory(); // undo never reaches across the A/B slots
    ab_.setButtonText(onB_ ? "B" : "A");
}

void AmpEditor::savePreset() {
    chooser_ = std::make_unique<juce::FileChooser>("Save Nightrig preset", juce::File(), "*.nrpreset");
    chooser_->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles, [this](const juce::FileChooser& fc) {
        const auto f = fc.getResult();
        if (f != juce::File()) f.withFileExtension("nrpreset").replaceWithText(proc_.saveStateText({ { "name", f.getFileNameWithoutExtension().toStdString() } }));
    });
}

void AmpEditor::loadPreset() {
    chooser_ = std::make_unique<juce::FileChooser>("Load Nightrig preset", juce::File(), "*.nrpreset");
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this](const juce::FileChooser& fc) {
        const auto f = fc.getResult();
        if (f.existsAsFile()) proc_.loadStateUndoable(f.loadFileAsString().toStdString());
    });
}

void AmpEditor::loadIr() {
    chooser_ = std::make_unique<juce::FileChooser>("Load cabinet impulse response", proc_.irFile(), "*.wav;*.aif;*.aiff;*.flac");
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this](const juce::FileChooser& fc) {
        const auto f = fc.getResult();
        if (f.existsAsFile() && !proc_.loadIrUndoable(f))
            juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Nightrig Amp",
                                                   "Could not read " + f.getFileName() + ". The current cabinet stays loaded.");
    });
}

bool AmpEditor::keyPressed(const juce::KeyPress& k) {
    if (k == juce::KeyPress('z', juce::ModifierKeys::commandModifier, 0)) { proc_.undo(); return true; }
    if (k == juce::KeyPress('z', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier, 0)) { proc_.redo(); return true; }
    if (k == juce::KeyPress('b', juce::ModifierKeys::noModifiers, 0)) { bypass_.triggerClick(); return true; }
    const int number = k.getTextCharacter() - '1'; // keys 1..8 pick an amplifier
    if (k.getModifiers() == juce::ModifierKeys() && number >= 0 && number < amp::kNumHeads) { selectHead(number); return true; }
    return false;
}

// ---------------------------------------------------------------------------
void AmpEditor::paint(juce::Graphics& g) { g.fillAll(col(lnf_.palette().background)); }

void AmpEditor::resized() {
    content_.setBounds(0, 0, kWidth, kHeight);
    content_.setTransform(juce::AffineTransform::scale(static_cast<float>(getWidth()) / kWidth, static_cast<float>(getHeight()) / kHeight));
}

void AmpEditor::layoutContent() {
    auto header = juce::Rectangle<int>(10, 8, kWidth - 20, 34);
    header.removeFromLeft(318);
    quality_.setBounds(header.removeFromLeft(92).reduced(2));
    const std::pair<juce::Component*, int> items[] = { { &bypass_, 78 }, { &delta_, 68 }, { &match_, 72 }, { &ab_, 36 }, { &undo_, 56 },
                                                       { &redo_, 56 }, { &save_, 56 }, { &load_, 56 }, { &scale_, 82 } };
    for (auto& [c, w] : items) c->setBounds(header.removeFromLeft(w).reduced(2));
    for (int h = 0; h < amp::kNumHeads; ++h)
        cards_[static_cast<size_t>(h)]->setBounds(10 + h * 1020 / amp::kNumHeads, 50, 1020 / amp::kNumHeads - 1, 100);
    bright_.setBounds(912, 362, 72, 28);

    const int top = 474, height = 104;
    source_.setBounds(24, top + 6, 124, 24);
    inGain_->setBounds(150, top - 6, 74, height - 8); gate_->setBounds(224, top - 6, 74, height - 8); inMeter_.setBounds(304, top, 12, height - 14);
    sag_->setBounds(342, top - 6, 70, height - 8); bias_->setBounds(412, top - 6, 70, height - 8);
    cab_.setBounds(508, top, 206, 24); irName_.setBounds(506, top + 24, 210, 16);
    mic_.setBounds(508, top + 44, 100, 24); loadIr_.setBounds(612, top + 44, 102, 24); cabOn_.setBounds(508, top + 72, 60, 24);
    micPos_->setBounds(718, top - 6, 72, height - 8); micDist_->setBounds(790, top - 6, 72, height - 8); room_->setBounds(862, top - 6, 60, height - 8);
    outGain_->setBounds(940, top - 6, 66, height - 8); outMeter_.setBounds(1006, top, 12, height - 14);
    int px = 12;
    for (size_t i = 0; i < pedals_.size(); ++i) {
        const int w = 13 + 52 * pedals_[i]->numKnobs();
        pedals_[i]->setBounds(px, 622, w, 142);
        px += w + (i == 2 ? 24 : 7); // a wider gap marks where the amplifier sits
    }
    contrast_.setBounds(12, kHeight - 32, 122, 24);
    latency_.setBounds(kWidth - 232, kHeight - 32, 220, 22);
}

void AmpEditor::paintPanel(juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title) {
    const auto& p = lnf_.palette();
    g.setColour(col(p.surface)); g.fillRoundedRectangle(r.toFloat(), ui::kCornerRadius);
    g.setColour(col(p.outline)); g.drawRoundedRectangle(r.toFloat().reduced(0.5f), ui::kCornerRadius, 1.0f);
    g.setColour(col(p.textDim)); g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    g.drawText(title, r.reduced(12, 6).removeFromTop(14), juce::Justification::centredLeft);
}

void AmpEditor::paintHead(juce::Graphics& g, juce::Rectangle<float> r) {
    const auto& p = lnf_.palette();
    const int head = juce::jmax(0, shownHead_);
    const auto accent = tint(head);
    // Handle, cabinet, grille, control plate: a neutral head drawn in Nightrig's own style.
    g.setColour(col(p.surfaceRaised).brighter(0.15f));
    g.drawRoundedRectangle(r.getCentreX() - 70.0f, r.getY() + 1.0f, 140.0f, 22.0f, 9.0f, 5.0f);
    auto box = r.withTrimmedTop(12.0f);
    g.setGradientFill(juce::ColourGradient(col(p.surfaceRaised).brighter(0.10f), 0, box.getY(), col(p.surface).darker(0.3f), 0, box.getBottom(), false));
    g.fillRoundedRectangle(box, 12.0f);
    g.setColour(accent.withAlpha(0.65f)); g.drawRoundedRectangle(box.reduced(1.0f), 12.0f, 1.6f);

    auto inner = box.reduced(14.0f);
    auto grille = inner.removeFromTop(118.0f);
    inner.removeFromTop(8.0f);
    g.setColour(col(p.background).darker(0.5f)); g.fillRoundedRectangle(grille, 6.0f);
    {
        juce::Graphics::ScopedSaveState clip(g);
        juce::Path area; area.addRoundedRectangle(grille, 6.0f); g.reduceClipRegion(area);
        // Power tubes behind the grille; the glow follows the playing level.
        for (int i = 0; i < 4; ++i) {
            const float cx = grille.getRight() - 210.0f + 54.0f * static_cast<float>(i), cy = grille.getCentreY() + 6.0f;
            const float glow = 0.30f + 0.65f * drive_;
            juce::ColourGradient halo(col(p.amber).withAlpha(glow * 0.55f), cx, cy + 12.0f, col(p.amber).withAlpha(0.0f), cx + 58.0f, cy + 12.0f, true);
            g.setGradientFill(halo); g.fillEllipse(cx - 58.0f, cy - 46.0f, 116.0f, 116.0f);
            juce::Path glass; glass.addRoundedRectangle(cx - 13.0f, cy - 36.0f, 26.0f, 74.0f, 12.0f);
            g.setColour(juce::Colours::white.withAlpha(0.07f)); g.fillPath(glass);
            g.setColour(juce::Colours::white.withAlpha(0.28f)); g.strokePath(glass, juce::PathStrokeType(1.0f));
            g.setColour(col(p.outline).brighter(0.1f)); g.fillRect(cx - 7.0f, cy - 18.0f, 14.0f, 40.0f);
            g.setColour(col(p.amber).withAlpha(0.45f + 0.55f * drive_)); g.fillRoundedRectangle(cx - 2.0f, cy - 22.0f, 4.0f, 48.0f, 2.0f);
        }
        g.setColour(juce::Colours::black.withAlpha(0.35f));
        for (float x = grille.getX(); x < grille.getRight(); x += 5.0f) g.drawVerticalLine(juce::roundToInt(x), grille.getY(), grille.getBottom());
        g.setColour(accent.withAlpha(0.05f));
        for (float y = grille.getY(); y < grille.getBottom(); y += 5.0f) g.drawHorizontalLine(juce::roundToInt(y), grille.getX(), grille.getRight());
    }
    const auto& n = amp::kHeadNames[static_cast<size_t>(head)];
    auto text = grille.reduced(24.0f, 14.0f).withTrimmedRight(250.0f).toNearestInt();
    g.setColour(accent); g.setFont(juce::FontOptions(34.0f, juce::Font::bold));
    g.drawText(n.make, text.removeFromTop(38), juce::Justification::centredLeft);
    g.setColour(col(p.text)); g.setFont(juce::FontOptions(21.0f));
    g.drawText(n.model, text.removeFromTop(27), juce::Justification::centredLeft);
    g.setColour(col(p.textDim)); g.setFont(juce::FontOptions(12.5f));
    g.drawText(juce::String("Circuit model: ") + modelOf(head).archetype, text.removeFromTop(20), juce::Justification::centredLeft);

    g.setGradientFill(juce::ColourGradient(col(p.surfaceRaised), 0, inner.getY(), col(p.surface), 0, inner.getBottom(), false));
    g.fillRoundedRectangle(inner, 6.0f);
    g.setColour(accent.withAlpha(0.35f)); g.drawRoundedRectangle(inner.reduced(0.5f), 6.0f, 1.0f);
}

void AmpEditor::paintContent(juce::Graphics& g) {
    const auto& p = lnf_.palette();
    g.setGradientFill(juce::ColourGradient(col(p.background), 0, 0, col(p.background).darker(0.4f), 0, static_cast<float>(kHeight), false));
    g.fillAll();
    auto header = juce::Rectangle<int>(10, 8, 320, 34);
    if (logo_.isValid()) g.drawImage(logo_, header.removeFromLeft(34).toFloat(), juce::RectanglePlacement::centred);
    header.removeFromLeft(8);
    g.setColour(col(p.text)); g.setFont(juce::FontOptions(18.0f, juce::Font::bold));
    g.drawText("Nightrig Amp", header.removeFromLeft(122), juce::Justification::centredLeft);
    g.setColour(col(p.textDim)); g.setFont(juce::FontOptions(11.0f));
    g.drawText("Auralune Nightrig " NIGHTRIG_VERSION_STRING, header, juce::Justification::centredLeft);

    paintHead(g, { 40.0f, 156.0f, 960.0f, 280.0f });
    paintPanel(g, { 12, 444, 312, 156 - 4 }, "INPUT");
    paintPanel(g, { 330, 444, 164, 152 }, "POWER AMP");
    paintPanel(g, { 500, 444, 428, 152 }, "CABINET");
    paintPanel(g, { 934, 444, 94, 152 }, "OUTPUT");
    g.setColour(col(p.textDim)); g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    g.drawText("PEDALS BEFORE THE AMP", 14, 603, 300, 16, juce::Justification::centredLeft);
    g.drawText("EFFECTS AFTER THE CABINET", pedals_[3]->getX() + 2, 603, 300, 16, juce::Justification::centredLeft);
}

} // namespace nightrig::juce_wrapper

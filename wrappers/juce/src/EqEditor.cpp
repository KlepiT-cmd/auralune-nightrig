#include "EqEditor.h"
#include "BinaryData.h"
#include "nightrig/core/Version.h"

namespace nightrig::juce_wrapper {

using juce::Colour;
static Colour col(uint32_t c) { return Colour(c); }

static void setupKnob(juce::Slider& s, const juce::String& title) {
    s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 70, 16);
    s.setTitle(title);                 // screen-reader label
    s.setWantsKeyboardFocus(true);     // arrow keys adjust, Tab moves focus
    s.setDoubleClickReturnValue(true, 0.0);
}

/** One complete gesture: the host sees a touch and the undo history records it. */
static void setAsGesture(juce::RangedAudioParameter& p, float normalised) {
    p.beginChangeGesture();
    p.setValueNotifyingHost(normalised);
    p.endChangeGesture();
}

// ---------------------------------------------------------------------------
ResponseView::ResponseView(NightrigProcessor& p, eq::NightrigEq& eq, ui::NightrigLookAndFeel& lnf)
    : proc_(p), eq_(eq), lnf_(lnf) {
    setTitle("EQ response curve");
    setDescription("Drag a band node to change frequency and gain; mouse wheel changes Q; double-click toggles the band.");
    startTimerHz(30);
}

void ResponseView::timerCallback() { eq_.analyser().compute(spectrum_); repaint(); }

float ResponseView::xForFreq(double f) const {
    return static_cast<float>(std::log(f / 20.0) / std::log(1000.0)) * static_cast<float>(getWidth());
}
double ResponseView::freqForX(float x) const { return 20.0 * std::pow(1000.0, x / static_cast<float>(juce::jmax(1, getWidth()))); }
float ResponseView::yForDb(double db) const {
    return static_cast<float>(getHeight()) * 0.5f * (1.0f - static_cast<float>(db / kRangeDb));
}
double ResponseView::dbForY(float y) const { return kRangeDb * (1.0 - 2.0 * y / juce::jmax(1, getHeight())); }

int ResponseView::hitBand(juce::Point<float> pt) const {
    for (int b = eq::kNumBands - 1; b >= 0; --b) {
        const auto& i = eq_.bandIndex(b);
        const auto& ps = eq_.params();
        const double f = ps.get(i.freq);
        const double gain = isGainType(static_cast<FilterType>(ps.getInt(i.type))) ? ps.get(i.gain) : 0.0;
        if (pt.getDistanceFrom({ xForFreq(f), yForDb(gain) }) < 10.0f) return b;
    }
    return -1;
}

void ResponseView::paint(juce::Graphics& g) {
    const auto& p = lnf_.palette();
    auto r = getLocalBounds().toFloat();
    g.setColour(col(p.surface)); g.fillRoundedRectangle(r, ui::kCornerRadius);

    // Grid: octaves and 6 dB lines.
    g.setFont(juce::FontOptions(10.0f));
    for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 }) {
        const float x = xForFreq(f);
        g.setColour(col(p.outline).withAlpha(0.5f)); g.drawVerticalLine(static_cast<int>(x), 0.0f, r.getBottom());
        g.setColour(col(p.textDim));
        g.drawText(f >= 1000 ? juce::String(f / 1000.0) + "k" : juce::String(static_cast<int>(f)), static_cast<int>(x) + 2, getHeight() - 14, 40, 12, juce::Justification::left);
    }
    for (int db = -18; db <= 18; db += 6) {
        const float y = yForDb(db);
        g.setColour(col(p.outline).withAlpha(db == 0 ? 0.9f : 0.4f)); g.drawHorizontalLine(static_cast<int>(y), 0.0f, r.getRight());
        g.setColour(col(p.textDim)); g.drawText(juce::String(db), 2, static_cast<int>(y) - 12, 30, 12, juce::Justification::left);
    }

    // Spectrum (post) — mapped -90..0 dBFS onto the view.
    if (!spectrum_.empty()) {
        juce::Path sp; sp.startNewSubPath(0, r.getBottom());
        for (float x = 0; x < r.getWidth(); x += 2.0f) {
            const double f = freqForX(x);
            const auto bin = static_cast<size_t>(juce::jlimit<double>(0, static_cast<double>(spectrum_.size() - 1), f / eq_.analyser().binFrequency(1)));
            const float level = juce::jlimit(0.0f, 1.0f, (spectrum_[bin] + 90.0f) / 90.0f);
            sp.lineTo(x, r.getBottom() - level * r.getHeight());
        }
        sp.lineTo(r.getRight(), r.getBottom()); sp.closeSubPath();
        g.setColour(col(p.spectrum)); g.fillPath(sp);
    }

    // Response curves: stereo/mid (silver->violet->teal) and side (amber, dashed).
    for (int ch = 1; ch >= 0; --ch) {
        juce::Path curve;
        bool first = true;
        for (float x = 0; x <= r.getWidth(); x += 1.5f) {
            const float y = yForDb(juce::jlimit(-kRangeDb, kRangeDb, eq_.responseDb(freqForX(x), ch)));
            if (first) { curve.startNewSubPath(x, y); first = false; } else curve.lineTo(x, y);
        }
        if (ch == 0) {
            juce::ColourGradient grad(col(p.silver), 0, 0, col(p.teal), r.getWidth(), 0, false);
            grad.addColour(0.5, col(p.violet));
            g.setGradientFill(grad);
            g.strokePath(curve, juce::PathStrokeType(2.2f));
        } else {
            juce::Path dashed; const float dash[] = { 4.0f, 4.0f };
            juce::PathStrokeType(1.2f).createDashedStroke(dashed, curve, dash, 2);
            g.setColour(col(p.amber).withAlpha(0.7f)); g.fillPath(dashed);
        }
    }

    // Band nodes + dynamic activity ring.
    for (int b = 0; b < eq::kNumBands; ++b) {
        const auto& i = eq_.bandIndex(b);
        const auto& ps = eq_.params();
        const bool on = ps.getBool(i.on);
        const double gain = isGainType(static_cast<FilterType>(ps.getInt(i.type))) ? ps.get(i.gain) : 0.0;
        const juce::Point<float> c(xForFreq(ps.get(i.freq)), yForDb(gain));
        const float dyn = eq_.dynamicGainDb(b);
        if (std::fabs(dyn) > 0.05f) {
            g.setColour(col(p.amber).withAlpha(0.8f));
            g.drawLine(c.x, c.y, c.x, yForDb(gain + dyn), 3.0f);
        }
        g.setColour(on ? col(p.violet) : col(p.outline));
        g.fillEllipse(c.x - 7, c.y - 7, 14, 14);
        g.setColour(col(p.text));
        g.setFont(juce::FontOptions(10.0f));
        g.drawText(juce::String(b + 1), static_cast<int>(c.x) - 7, static_cast<int>(c.y) - 7, 14, 14, juce::Justification::centred);
    }
    if (eq_.activePhase() == eq::Phase::Linear) {
        g.setColour(col(p.teal)); g.setFont(juce::FontOptions(11.0f));
        g.drawText("LINEAR PHASE (dynamic bands inactive)", getLocalBounds().reduced(8), juce::Justification::topRight);
    }
}

void ResponseView::mouseDown(const juce::MouseEvent& e) {
    dragging_ = hitBand(e.position);
    if (dragging_ >= 0) {
        proc_.undoManager().beginNewTransaction();
        proc_.parameterFor(eq_.bandIndex(dragging_).freq)->beginChangeGesture();
        proc_.parameterFor(eq_.bandIndex(dragging_).gain)->beginChangeGesture();
    }
}

void ResponseView::mouseDrag(const juce::MouseEvent& e) {
    if (dragging_ < 0) return;
    auto* f = proc_.parameterFor(eq_.bandIndex(dragging_).freq);
    auto* gp = proc_.parameterFor(eq_.bandIndex(dragging_).gain);
    f->setValueNotifyingHost(f->convertTo0to1(static_cast<float>(freqForX(e.position.x))));
    gp->setValueNotifyingHost(gp->convertTo0to1(static_cast<float>(dbForY(e.position.y))));
    auto* on = proc_.parameterFor(eq_.bandIndex(dragging_).on);
    if (on->getValue() < 0.5f) setAsGesture(*on, 1.0f); // same undo step as the drag
}

void ResponseView::mouseUp(const juce::MouseEvent&) {
    if (dragging_ >= 0) {
        proc_.parameterFor(eq_.bandIndex(dragging_).freq)->endChangeGesture();
        proc_.parameterFor(eq_.bandIndex(dragging_).gain)->endChangeGesture();
    }
    dragging_ = -1;
}

void ResponseView::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) {
    const int b = hitBand(e.position);
    if (b < 0) return;
    auto* q = proc_.parameterFor(eq_.bandIndex(b).q);
    proc_.undoManager().beginNewTransaction();
    setAsGesture(*q, juce::jlimit(0.0f, 1.0f, q->getValue() + w.deltaY * 0.1f));
}

void ResponseView::mouseDoubleClick(const juce::MouseEvent& e) {
    const int b = hitBand(e.position);
    if (b < 0) return;
    auto* on = proc_.parameterFor(eq_.bandIndex(b).on);
    proc_.undoManager().beginNewTransaction();
    setAsGesture(*on, on->getValue() < 0.5f ? 1.0f : 0.0f);
}

// ---------------------------------------------------------------------------
BandStrip::BandStrip(NightrigProcessor& p, int band) : band_(band) {
    const auto id = [band](const char* s) { return "b" + std::to_string(band + 1) + "." + s; };
    auto* um = &p.undoManager();
    const juce::String n = "Band " + juce::String(band + 1) + " ";

    caption_.setText(juce::String(band + 1), juce::dontSendNotification);
    caption_.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(caption_);

    on_.setButtonText("On"); on_.setTitle(n + "on"); addAndMakeVisible(on_);
    onAtt_ = std::make_unique<juce::ButtonParameterAttachment>(*p.parameterFor(id("on")), on_, um);
    dyn_.setButtonText("Dyn"); dyn_.setTitle(n + "dynamic"); addAndMakeVisible(dyn_);
    dynAtt_ = std::make_unique<juce::ButtonParameterAttachment>(*p.parameterFor(id("dyn")), dyn_, um);

    for (auto* cb : { &type_, &place_ }) addAndMakeVisible(*cb);
    type_.addItemList(p.parameterFor(id("type"))->getAllValueStrings(), 1); type_.setTitle(n + "type");
    place_.addItemList(p.parameterFor(id("place"))->getAllValueStrings(), 1); place_.setTitle(n + "placement");
    typeAtt_ = std::make_unique<juce::ComboBoxParameterAttachment>(*p.parameterFor(id("type")), type_, um);
    placeAtt_ = std::make_unique<juce::ComboBoxParameterAttachment>(*p.parameterFor(id("place")), place_, um);

    const std::pair<juce::Slider*, const char*> knobs[] = { { &freq_, "freq" }, { &gain_, "gain" }, { &q_, "q" }, { &thr_, "dyn.thr" }, { &range_, "dyn.range" } };
    for (auto& [s, pid] : knobs) {
        setupKnob(*s, n + p.parameterFor(id(pid))->getName(64));
        addAndMakeVisible(*s);
        sliders_.push_back(std::make_unique<juce::SliderParameterAttachment>(*p.parameterFor(id(pid)), *s, um));
    }
}

void BandStrip::paint(juce::Graphics& g) {
    if (auto* l = dynamic_cast<ui::NightrigLookAndFeel*>(&getLookAndFeel())) {
        g.setColour(col(l->palette().surface)); g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(2.0f), ui::kCornerRadius);
        g.setColour(col(l->palette().textDim));
        g.setFont(juce::FontOptions(10.0f));
        const std::pair<juce::Slider*, const char*> caps[] = { { &freq_, "FREQ" }, { &gain_, "GAIN" }, { &q_, "Q" }, { &thr_, "THR" }, { &range_, "RANGE" } };
        for (auto& [s, t] : caps) g.drawText(t, s->getBounds().getX(), s->getBounds().getY() - 2, s->getWidth(), 10, juce::Justification::centred);
    }
}

void BandStrip::resized() {
    auto r = getLocalBounds().reduced(6);
    caption_.setBounds(r.removeFromTop(16));
    auto row = r.removeFromTop(24); on_.setBounds(row.removeFromLeft(row.getWidth() / 2)); dyn_.setBounds(row);
    type_.setBounds(r.removeFromTop(24).reduced(0, 2));
    place_.setBounds(r.removeFromTop(24).reduced(0, 2));
    r.removeFromTop(6);
    const int h = r.getHeight() / 3;
    auto top = r.removeFromTop(h).withTrimmedTop(8); freq_.setBounds(top.removeFromLeft(top.getWidth() / 2)); gain_.setBounds(top);
    auto mid = r.removeFromTop(h).withTrimmedTop(8); q_.setBounds(mid.removeFromLeft(mid.getWidth() / 2)); thr_.setBounds(mid);
    range_.setBounds(r.withTrimmedTop(8).withSizeKeepingCentre(r.getWidth() / 2, r.getHeight() - 8));
}

// ---------------------------------------------------------------------------
EqEditor::EqEditor(NightrigProcessor& p)
    : juce::AudioProcessorEditor(p), proc_(p), eq_(dynamic_cast<eq::NightrigEq&>(p.module())), response_(p, eq_, lnf_) {
    setLookAndFeel(&lnf_);
    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
        if (juce::String(BinaryData::originalFilenames[i]).contains("128")) {
            int size = 0;
            if (auto* d = BinaryData::getNamedResource(BinaryData::namedResourceList[i], size)) logo_ = juce::ImageCache::getFromMemory(d, size);
        }

    addAndMakeVisible(response_);
    for (int b = 0; b < eq::kNumBands; ++b) { strips_[static_cast<size_t>(b)] = std::make_unique<BandStrip>(p, b); addAndMakeVisible(*strips_[static_cast<size_t>(b)]); }

    auto* um = &p.undoManager();
    for (auto& [cb, id] : std::initializer_list<std::pair<juce::ComboBox*, const char*>>{ { &phase_, "eq.phase" }, { &quality_, "quality" } }) {
        cb->addItemList(p.parameterFor(id)->getAllValueStrings(), 1);
        cb->setTitle(p.parameterFor(id)->getName(64));
        addAndMakeVisible(*cb);
        comboAtts_.push_back(std::make_unique<juce::ComboBoxParameterAttachment>(*p.parameterFor(id), *cb, um));
    }
    setupKnob(outGain_, "Output gain"); addAndMakeVisible(outGain_);
    sliderAtts_.push_back(std::make_unique<juce::SliderParameterAttachment>(*p.parameterFor("out.gain"), outGain_, um));
    for (auto& [b, id, text] : std::initializer_list<std::tuple<juce::ToggleButton*, const char*, const char*>>{
             { &bypass_, "bypass", "Bypass" }, { &delta_, "delta", "Delta" }, { &match_, "match", "Match" } }) {
        b->setButtonText(text); b->setTitle(text); addAndMakeVisible(*b);
        buttonAtts_.push_back(std::make_unique<juce::ButtonParameterAttachment>(*p.parameterFor(id), *b, um));
    }
    contrast_.setButtonText("High contrast"); addAndMakeVisible(contrast_);
    contrast_.onClick = [this] { lnf_.setHighContrast(contrast_.getToggleState()); sendLookAndFeelChange(); repaint(); };

    scale_.addItemList({ "75%", "100%", "125%", "150%", "200%" }, 1);
    scale_.setSelectedId(2, juce::dontSendNotification);
    scale_.setTitle("UI scale");
    scale_.onChange = [this] {
        const float s[] = { 0.75f, 1.0f, 1.25f, 1.5f, 2.0f };
        const float f = s[juce::jlimit(0, 4, scale_.getSelectedItemIndex())];
        setSize(static_cast<int>(ui::kBaseWidth * f), static_cast<int>(ui::kBaseHeight * f));
    };
    addAndMakeVisible(scale_);

    stateA_ = p.saveStateText();
    ab_.setTitle("A/B compare"); ab_.onClick = [this] { toggleAB(); };
    undo_.onClick = [this] { proc_.undo(); };
    redo_.onClick = [this] { proc_.redo(); };
    save_.onClick = [this] { savePreset(); };
    load_.onClick = [this] { loadPreset(); };
    for (auto* b : { &ab_, &undo_, &redo_, &save_, &load_ }) addAndMakeVisible(*b);
    for (auto* l : { &latency_, &matchInfo_ }) { l->setJustificationType(juce::Justification::centredRight); addAndMakeVisible(*l); }

    setWantsKeyboardFocus(true);
    setResizable(true, true);
    setResizeLimits(static_cast<int>(ui::kBaseWidth * ui::kMinScale), static_cast<int>(ui::kBaseHeight * ui::kMinScale),
                    static_cast<int>(ui::kBaseWidth * ui::kMaxScale), static_cast<int>(ui::kBaseHeight * ui::kMaxScale));
    setSize(ui::kBaseWidth, ui::kBaseHeight);
    startTimerHz(10);
}

EqEditor::~EqEditor() { setLookAndFeel(nullptr); }

void EqEditor::timerCallback() {
    const int lat = eq_.latencySamples();
    latency_.setText("Latency " + juce::String(lat) + " smp (" + juce::String(1000.0 * lat / juce::jmax(1.0, eq_.sampleRate()), 1) + " ms)",
                     juce::dontSendNotification);
    matchInfo_.setText(match_.getToggleState() ? "Match " + juce::String(eq_.loudnessMatchDb(), 1) + " dB" : juce::String(),
                       juce::dontSendNotification);
}

void EqEditor::toggleAB() {
    if (onB_) { stateB_ = proc_.saveStateText(); proc_.loadStateText(stateA_); }
    else { stateA_ = proc_.saveStateText(); if (!stateB_.empty()) proc_.loadStateText(stateB_); }
    onB_ = !onB_;
    proc_.discardHistory(); // undo never reaches across the A/B slots
    ab_.setButtonText(onB_ ? "B" : "A");
}

void EqEditor::savePreset() {
    chooser_ = std::make_unique<juce::FileChooser>("Save Nightrig preset", juce::File(), "*.nrpreset");
    chooser_->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles, [this](const juce::FileChooser& fc) {
        const auto f = fc.getResult();
        if (f != juce::File()) f.withFileExtension("nrpreset").replaceWithText(proc_.saveStateText({ { "name", f.getFileNameWithoutExtension().toStdString() } }));
    });
}

void EqEditor::loadPreset() {
    chooser_ = std::make_unique<juce::FileChooser>("Load Nightrig preset", juce::File(), "*.nrpreset");
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this](const juce::FileChooser& fc) {
        const auto f = fc.getResult();
        if (f.existsAsFile()) proc_.loadStateUndoable(f.loadFileAsString().toStdString());
    });
}

bool EqEditor::keyPressed(const juce::KeyPress& k) {
    if (k == juce::KeyPress('z', juce::ModifierKeys::commandModifier, 0)) { proc_.undo(); return true; }
    if (k == juce::KeyPress('z', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier, 0)) { proc_.redo(); return true; }
    if (k == juce::KeyPress('b', juce::ModifierKeys::noModifiers, 0)) { bypass_.triggerClick(); return true; }
    if (k == juce::KeyPress('d', juce::ModifierKeys::noModifiers, 0)) { delta_.triggerClick(); return true; }
    return false;
}

void EqEditor::paint(juce::Graphics& g) {
    const auto& p = lnf_.palette();
    g.setGradientFill(juce::ColourGradient(col(p.background), 0, 0, col(p.background).darker(0.4f), 0, static_cast<float>(getHeight()), false));
    g.fillAll();
    auto header = getLocalBounds().removeFromTop(44).reduced(10, 6);
    if (logo_.isValid()) g.drawImage(logo_, header.removeFromLeft(32).toFloat(), juce::RectanglePlacement::centred);
    header.removeFromLeft(8);
    g.setColour(col(p.text)); g.setFont(juce::FontOptions(18.0f, juce::Font::bold));
    g.drawText("Nightrig EQ", header.removeFromLeft(140), juce::Justification::centredLeft);
    g.setColour(col(p.textDim)); g.setFont(juce::FontOptions(11.0f));
    g.drawText("Auralune Nightrig " NIGHTRIG_VERSION_STRING, header.removeFromLeft(180), juce::Justification::centredLeft);
}

void EqEditor::resized() {
    auto r = getLocalBounds().reduced(10);
    auto header = r.removeFromTop(34);
    header.removeFromLeft(330);
    const int w = header.getWidth() / 15;
    phase_.setBounds(header.removeFromLeft(w * 3).reduced(2));
    quality_.setBounds(header.removeFromLeft(w * 2).reduced(2));
    for (juce::Component* c : { static_cast<juce::Component*>(&bypass_), static_cast<juce::Component*>(&delta_), static_cast<juce::Component*>(&match_),
                                static_cast<juce::Component*>(&ab_), static_cast<juce::Component*>(&undo_), static_cast<juce::Component*>(&redo_),
                                static_cast<juce::Component*>(&save_), static_cast<juce::Component*>(&load_) })
        c->setBounds(header.removeFromLeft(w).reduced(2));
    scale_.setBounds(header.reduced(2));

    auto footer = r.removeFromBottom(22);
    contrast_.setBounds(footer.removeFromLeft(130));
    latency_.setBounds(footer.removeFromRight(220));
    matchInfo_.setBounds(footer.removeFromRight(140));

    auto right = r.removeFromRight(90);
    outGain_.setBounds(right.removeFromTop(110));
    response_.setBounds(r.removeFromTop(r.getHeight() * 45 / 100).reduced(2));
    const int sw = r.getWidth() / eq::kNumBands;
    for (auto& st : strips_) st->setBounds(r.removeFromLeft(sw));
}

} // namespace nightrig::juce_wrapper

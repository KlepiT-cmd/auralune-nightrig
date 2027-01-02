#include "EditorParts.h"
#include "BinaryData.h"
#include "nightrig/core/Version.h"

namespace nightrig::juce_wrapper {

using juce::Colour;
static Colour col(uint32_t c) { return Colour(c); }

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
    if (getHeight() < 130) { // low panels: switch and type share one line, the knobs get the rest
        auto top = r.removeFromTop(24);
        if (type_.isVisible()) type_.setBounds(top.removeFromRight(top.getWidth() * 11 / 20).withTrimmedLeft(4));
        on_.setBounds(top);
    } else {
        on_.setBounds(r.removeFromTop(24));
        auto selector = r.removeFromTop(26);
        if (type_.isVisible()) type_.setBounds(selector.reduced(3, 1));
    }
    r.removeFromTop(2);
    const int w = r.getWidth() / juce::jmax(1, numKnobs());
    for (auto& k : knobs_) k->setBounds(r.removeFromLeft(w));
}

// ---------------------------------------------------------------------------
HeadCard::HeadCard(const HeadLook& look, ui::NightrigLookAndFeel& lnf) : juce::Button("head"), look_(look), lnf_(lnf) {
    setTitle(juce::String(look.make) + " " + look.model);
    setDescription(look.archetype);
    setClickingTogglesState(false);
}

void HeadCard::paintButton(juce::Graphics& g, bool highlighted, bool down) {
    const auto& p = lnf_.palette();
    const bool on = getToggleState();
    auto r = getLocalBounds().toFloat().reduced(2.0f);
    g.setColour(col(on ? p.surfaceRaised : p.surface).brighter(down ? 0.15f : highlighted ? 0.08f : 0.0f));
    g.fillRoundedRectangle(r, ui::kCornerRadius);
    if (on) {
        g.setGradientFill(juce::ColourGradient(look_.tint.withAlpha(0.30f), r.getX(), r.getY(), look_.tint.withAlpha(0.0f), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle(r, ui::kCornerRadius);
    }
    const bool focus = hasKeyboardFocus(true);
    g.setColour(focus ? col(p.teal) : on ? look_.tint : col(p.outline));
    g.drawRoundedRectangle(r, ui::kCornerRadius, focus || on ? 2.0f : 1.0f);

    auto t = getLocalBounds().reduced(9, 9);
    g.setColour(on ? look_.tint : col(p.text));
    g.setFont(juce::FontOptions(16.0f, juce::Font::bold));
    g.drawFittedText(look_.make, t.removeFromTop(19), juce::Justification::centredLeft, 1, 0.8f);
    g.setColour(col(p.text));
    g.setFont(juce::FontOptions(12.5f));
    g.drawFittedText(look_.model, t.removeFromTop(30), juce::Justification::topLeft, 2, 0.9f);
    g.setColour(col(p.textDim));
    g.setFont(juce::FontOptions(10.5f));
    g.drawFittedText(look_.archetype, t, juce::Justification::bottomLeft, 2, 0.8f);
}

// ---------------------------------------------------------------------------
void paintAmpHead(juce::Graphics& g, ui::NightrigLookAndFeel& lnf, juce::Rectangle<float> r, const HeadLook& look, float drive, float grilleHeight, bool tubes) {
    const auto& p = lnf.palette();
    const auto accent = look.tint;
    // Handle, cabinet, grille, control plate: a neutral head drawn in Nightrig's own style.
    g.setColour(col(p.surfaceRaised).brighter(0.15f));
    g.drawRoundedRectangle(r.getCentreX() - 70.0f, r.getY() + 1.0f, 140.0f, 22.0f, 9.0f, 5.0f);
    auto box = r.withTrimmedTop(12.0f);
    g.setGradientFill(juce::ColourGradient(col(p.surfaceRaised).brighter(0.10f), 0, box.getY(), col(p.surface).darker(0.3f), 0, box.getBottom(), false));
    g.fillRoundedRectangle(box, 12.0f);
    g.setColour(accent.withAlpha(0.65f)); g.drawRoundedRectangle(box.reduced(1.0f), 12.0f, 1.6f);

    auto inner = box.reduced(14.0f);
    auto grille = inner.removeFromTop(grilleHeight);
    inner.removeFromTop(8.0f);
    g.setColour(col(p.background).darker(0.5f)); g.fillRoundedRectangle(grille, 6.0f);
    {
        juce::Graphics::ScopedSaveState clip(g);
        juce::Path area; area.addRoundedRectangle(grille, 6.0f); g.reduceClipRegion(area);
        // Power tubes behind the grille; the glow follows the playing level.
        for (int i = 0; tubes && i < 4; ++i) {
            const float cx = grille.getRight() - 210.0f + 54.0f * static_cast<float>(i), cy = grille.getCentreY() + juce::jmin(6.0f, grilleHeight * 0.5f - 44.0f);
            const float glow = 0.30f + 0.65f * drive;
            juce::ColourGradient halo(col(p.amber).withAlpha(glow * 0.55f), cx, cy + 12.0f, col(p.amber).withAlpha(0.0f), cx + 58.0f, cy + 12.0f, true);
            g.setGradientFill(halo); g.fillEllipse(cx - 58.0f, cy - 46.0f, 116.0f, 116.0f);
            juce::Path glass; glass.addRoundedRectangle(cx - 13.0f, cy - 36.0f, 26.0f, 74.0f, 12.0f);
            g.setColour(juce::Colours::white.withAlpha(0.07f)); g.fillPath(glass);
            g.setColour(juce::Colours::white.withAlpha(0.28f)); g.strokePath(glass, juce::PathStrokeType(1.0f));
            g.setColour(col(p.outline).brighter(0.1f)); g.fillRect(cx - 7.0f, cy - 18.0f, 14.0f, 40.0f);
            g.setColour(col(p.amber).withAlpha(0.45f + 0.55f * drive)); g.fillRoundedRectangle(cx - 2.0f, cy - 22.0f, 4.0f, 48.0f, 2.0f);
        }
        // Transistor amplifiers show a row of level lamps instead.
        for (int i = 0; !tubes && i < 10; ++i) {
            const auto lamp = juce::Rectangle<float>(12.0f, 30.0f).withCentre({ grille.getRight() - 222.0f + 20.0f * static_cast<float>(i), grille.getCentreY() });
            const bool lit = drive * 10.0f > static_cast<float>(i) + 0.5f;
            const auto c = i > 7 ? col(p.amber) : accent;
            if (lit) { g.setColour(c.withAlpha(0.25f)); g.fillRoundedRectangle(lamp.expanded(4.0f), 6.0f); }
            g.setColour(c.withAlpha(lit ? 0.95f : 0.16f)); g.fillRoundedRectangle(lamp, 3.0f);
        }
        g.setColour(juce::Colours::black.withAlpha(0.35f));
        for (float x = grille.getX(); x < grille.getRight(); x += 5.0f) g.drawVerticalLine(juce::roundToInt(x), grille.getY(), grille.getBottom());
        g.setColour(accent.withAlpha(0.05f));
        for (float y = grille.getY(); y < grille.getBottom(); y += 5.0f) g.drawHorizontalLine(juce::roundToInt(y), grille.getX(), grille.getRight());
    }
    auto text = grille.reduced(24.0f, juce::jmin(14.0f, (grilleHeight - 85.0f) * 0.5f)).withTrimmedRight(250.0f).toNearestInt();
    g.setColour(accent); g.setFont(juce::FontOptions(34.0f, juce::Font::bold));
    g.drawText(look.make, text.removeFromTop(38), juce::Justification::centredLeft);
    g.setColour(col(p.text)); g.setFont(juce::FontOptions(21.0f));
    g.drawText(look.model, text.removeFromTop(27), juce::Justification::centredLeft);
    g.setColour(col(p.textDim)); g.setFont(juce::FontOptions(12.5f));
    g.drawText(juce::String("Circuit model: ") + look.archetype, text.removeFromTop(20), juce::Justification::centredLeft);

    g.setGradientFill(juce::ColourGradient(col(p.surfaceRaised), 0, inner.getY(), col(p.surface), 0, inner.getBottom(), false));
    g.fillRoundedRectangle(inner, 6.0f);
    g.setColour(accent.withAlpha(0.35f)); g.drawRoundedRectangle(inner.reduced(0.5f), 6.0f, 1.0f);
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
EditorHeader::EditorHeader(NightrigProcessor& p, ui::NightrigLookAndFeel& lnf, const juce::String& product) : proc_(p), lnf_(lnf), product_(product) {
    int size = 0;
    if (const auto* d = BinaryData::getNamedResource("auralunenightrigicon128_png", size)) logo_ = juce::ImageCache::getFromMemory(d, size);
    auto* quality = p.parameterFor("quality");
    quality_.addItemList(quality->getAllValueStrings(), 1);
    quality_.setTitle(quality->getName(64));
    qualityAtt_ = std::make_unique<juce::ComboBoxParameterAttachment>(*quality, quality_, &p.undoManager());
    const auto toggle = [&](juce::ToggleButton& b, const char* id, const char* text) {
        b.setButtonText(text); b.setTitle(p.parameterFor(id)->getName(64));
        buttonAtts_.push_back(std::make_unique<juce::ButtonParameterAttachment>(*p.parameterFor(id), b, &p.undoManager()));
    };
    toggle(bypass_, "bypass", "Bypass"); toggle(delta_, "delta", "Delta"); toggle(match_, "match", "Match");
    scale_.addItemList({ "75%", "100%", "125%", "150%", "200%" }, 1);
    scale_.setSelectedId(2, juce::dontSendNotification);
    scale_.setTitle("UI scale");
    scale_.onChange = [this] {
        const float s[] = { 0.75f, 1.0f, 1.25f, 1.5f, 2.0f };
        if (onScale) onScale(s[juce::jlimit(0, 4, scale_.getSelectedItemIndex())]);
    };
    stateA_ = p.saveStateText();
    ab_.setTitle("A/B compare"); ab_.onClick = [this] { toggleAB(); };
    undo_.onClick = [this] { proc_.undo(); };
    redo_.onClick = [this] { proc_.redo(); };
    save_.onClick = [this] { savePreset(); };
    load_.onClick = [this] { loadPreset(); };
    for (auto* c : std::initializer_list<juce::Component*>{ &quality_, &bypass_, &delta_, &match_, &ab_, &undo_, &redo_, &save_, &load_, &scale_ }) addAndMakeVisible(c);
}

void EditorHeader::paint(juce::Graphics& g) {
    const auto& p = lnf_.palette();
    auto r = getLocalBounds().withWidth(quality_.getX());
    if (logo_.isValid()) g.drawImage(logo_, r.removeFromLeft(34).toFloat(), juce::RectanglePlacement::centred);
    r.removeFromLeft(8);
    g.setColour(col(p.text)); g.setFont(juce::FontOptions(18.0f, juce::Font::bold));
    g.drawText(product_, r.removeFromLeft(176), juce::Justification::centredLeft);
    g.setColour(col(p.textDim)); g.setFont(juce::FontOptions(11.0f));
    g.drawText("Auralune " NIGHTRIG_VERSION_STRING, r, juce::Justification::centredLeft);
}

void EditorHeader::resized() {
    auto r = getLocalBounds();
    const std::pair<juce::Component*, int> items[] = { { &scale_, 82 }, { &load_, 56 }, { &save_, 56 }, { &redo_, 56 }, { &undo_, 56 }, { &ab_, 36 },
                                                       { &match_, 80 }, { &delta_, 76 }, { &bypass_, 86 }, { &quality_, 92 } };
    for (const auto& [c, w] : items) c->setBounds(r.removeFromRight(w).reduced(2));
}

void EditorHeader::toggleAB() {
    if (onB_) { stateB_ = proc_.saveStateText(); proc_.loadStateText(stateA_); }
    else { stateA_ = proc_.saveStateText(); if (!stateB_.empty()) proc_.loadStateText(stateB_); }
    onB_ = !onB_;
    proc_.discardHistory(); // undo never reaches across the A/B slots
    ab_.setButtonText(onB_ ? "B" : "A");
}

void EditorHeader::savePreset() {
    chooser_ = std::make_unique<juce::FileChooser>("Save Nightrig preset", juce::File(), "*.nrpreset");
    chooser_->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles, [this](const juce::FileChooser& fc) {
        const auto f = fc.getResult();
        if (f != juce::File()) f.withFileExtension("nrpreset").replaceWithText(proc_.saveStateText({ { "name", f.getFileNameWithoutExtension().toStdString() } }));
    });
}

void EditorHeader::loadPreset() {
    chooser_ = std::make_unique<juce::FileChooser>("Load Nightrig preset", juce::File(), "*.nrpreset");
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this](const juce::FileChooser& fc) {
        const auto f = fc.getResult();
        if (f.existsAsFile()) proc_.loadStateUndoable(f.loadFileAsString().toStdString());
    });
}

} // namespace nightrig::juce_wrapper

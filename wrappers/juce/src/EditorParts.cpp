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
    g.drawText(product_, r.removeFromLeft(148), juce::Justification::centredLeft);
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

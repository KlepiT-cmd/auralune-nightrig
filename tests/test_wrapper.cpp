// JUCE wrapper and editor behaviour: undo, host bypass, offline render, IR state.
// Built with -DNIGHTRIG_BUILD_WRAPPER_TESTS=ON (needs JUCE; runs in the CI plugin jobs).
#include "TestFramework.h"
#include "TestUtil.h"
#include "AmpEditor.h"
#include "NightrigProcessor.h"
#include "nightrig/acousticfx/NightrigAcousticFx.h"
#include "nightrig/amp/HeadNames.h"
#include "nightrig/bass/BassNames.h"
#include "nightrig/bass/NightrigBass.h"
#include "nightrig/drumfx/NightrigDrumFx.h"
#include "nightrig/eq/NightrigEq.h"
#include "nightrig/keysfx/NightrigKeysFx.h"
#include "nightrig/modules/Registry.h"
#include "nightrig/vocalfx/NightrigVocalFx.h"

#include <juce_audio_formats/juce_audio_formats.h>
#include <atomic>
#include <cstring>
#include <functional>
#include <tuple>

using namespace nightrig;
using juce_wrapper::NightrigProcessor;

static float value(NightrigProcessor& p, const char* id) { auto* q = p.parameterFor(id); return q->convertFrom0to1(q->getValue()); }
static void gesture(NightrigProcessor& p, const char* id, float v) { // what a knob or button attachment does
    p.undoManager().beginNewTransaction();
    auto* q = p.parameterFor(id);
    q->beginChangeGesture(); q->setValueNotifyingHost(q->convertTo0to1(v)); q->endChangeGesture();
}
static void clickTitle(juce::Component& root, const juce::String& title) {
    std::function<bool(juce::Component&)> visit = [&](juce::Component& c) {
        if (auto* b = dynamic_cast<juce::Button*>(&c); b != nullptr && b->getTitle() == title) { b->onClick(); return true; }
        for (auto* child : c.getChildren()) if (visit(*child)) return true;
        return false;
    };
    CHECK(visit(root));
}
static void clickHead(juce::Component& root, int head) {
    const auto& n = amp::kHeadNames[static_cast<size_t>(head)];
    clickTitle(root, juce::String(n.make) + " " + n.model);
}
static juce::File writeIr(const char* name, float decay) {
    const auto f = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile(name);
    f.deleteFile();
    juce::AudioBuffer<float> b(1, 2000);
    for (int i = 0; i < 2000; ++i) b.setSample(0, i, std::exp(-static_cast<float>(i) / decay));
    juce::WavAudioFormat wav;
    auto stream = f.createOutputStream();
    std::unique_ptr<juce::AudioFormatWriter> w(wav.createWriterFor(stream.get(), 48000.0, 1, 24, {}, 0));
    CHECK(w != nullptr);
    if (w) { stream.release(); w->writeFromAudioSampleBuffer(b, 0, 2000); }
    return f;
}

TEST("wrapper: undo and redo cover knobs, head switches and presets without losing edits") {
    NightrigProcessor p("nightrig.amp");
    std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
    gesture(p, "amp.treble", 9.0f);
    clickHead(*ed, 5);
    CHECK(value(p, "amp.head") == 5.0f);
    gesture(p, "amp.gain", 9.5f);
    gesture(p, "out.gain", -6.0f);
    p.undo(); CHECK_NEAR(value(p, "out.gain"), 0.0, 1e-3); CHECK_NEAR(value(p, "amp.gain"), 9.5, 1e-3); CHECK(value(p, "amp.head") == 5.0f);
    p.undo(); CHECK_NEAR(value(p, "amp.gain"), 6.0, 1e-3);
    p.undo(); CHECK(value(p, "amp.head") == 3.0f); CHECK_NEAR(value(p, "amp.treble"), 9.0, 1e-3);
    p.undo(); CHECK_NEAR(value(p, "amp.treble"), 6.0, 1e-3);
    for (int i = 0; i < 4; ++i) p.redo();
    CHECK(value(p, "amp.head") == 5.0f); CHECK_NEAR(value(p, "amp.gain"), 9.5, 1e-3); CHECK_NEAR(value(p, "out.gain"), -6.0, 1e-3);

    NightrigProcessor other("nightrig.amp"); gesture(other, "amp.bass", 1.0f);
    CHECK(p.loadStateUndoable(other.saveStateText()));
    CHECK_NEAR(value(p, "amp.bass"), 1.0, 1e-3);
    p.undo(); CHECK(value(p, "amp.head") == 5.0f); CHECK_NEAR(value(p, "amp.gain"), 9.5, 1e-3);

    juce::MemoryBlock project; other.getStateInformation(project);
    p.setStateInformation(project.getData(), static_cast<int>(project.getSize()));
    p.undo(); CHECK_NEAR(value(p, "amp.bass"), 1.0, 1e-3); // the restored project is the new starting point
}

TEST("wrapper: choosing a keyboard loads its sound as one undo step and remembers edits") {
    NightrigProcessor p("nightrig.keysfx");
    std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
    gesture(p, "voice.body", 8.0f);
    clickTitle(*ed, keysfx::keyboards()[4].name);
    CHECK(value(p, "keys.type") == 4.0f); CHECK(value(p, "rotary.on") == 1.0f); CHECK_NEAR(value(p, "voice.body"), 5.0, 1e-3);
    gesture(p, "rotary.speed", 2.0f);
    clickTitle(*ed, keysfx::keyboards()[0].name);
    CHECK_NEAR(value(p, "voice.body"), 8.0, 1e-3); CHECK(value(p, "rotary.on") == 0.0f);
    clickTitle(*ed, keysfx::keyboards()[4].name);
    CHECK(value(p, "rotary.speed") == 2.0f);
    p.undo(); CHECK(value(p, "keys.type") == 0.0f); CHECK_NEAR(value(p, "voice.body"), 8.0, 1e-3); CHECK(value(p, "rotary.on") == 0.0f);
    p.redo(); CHECK(value(p, "keys.type") == 4.0f); CHECK(value(p, "rotary.speed") == 2.0f);
}

TEST("wrapper: a factory sound loads as one undo step") {
    NightrigProcessor p("nightrig.keysfx");
    std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
    std::function<juce::ComboBox*(juce::Component&)> find = [&](juce::Component& c) -> juce::ComboBox* {
        if (auto* b = dynamic_cast<juce::ComboBox*>(&c); b != nullptr && b->getTitle() == "Factory sounds") return b;
        for (auto* child : c.getChildren()) if (auto* b = find(*child)) return b;
        return nullptr;
    };
    auto* sounds = find(*ed); REQUIRE(sounds != nullptr);
    CHECK(sounds->getNumItems() == 22);
    int index = -1; for (int i = 0; i < sounds->getNumItems(); ++i) if (sounds->getItemText(i) == "Ember Intro Pulse") index = i;
    REQUIRE(index >= 0);
    sounds->setSelectedItemIndex(index, juce::sendNotificationSync);
    CHECK(value(p, "keys.type") == 7.0f); CHECK(value(p, "chop.on") == 1.0f); CHECK(value(p, "layer.type") == 4.0f);
    p.undo(); CHECK(value(p, "keys.type") == 0.0f); CHECK(value(p, "chop.on") == 0.0f);
}

TEST("wrapper: choosing a drum and a drum preset are one undo step each") {
    NightrigProcessor p("nightrig.drumfx");
    std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
    gesture(p, "voice.body", 8.0f);
    clickTitle(*ed, drumfx::drums()[2].name);
    CHECK(value(p, "drum.type") == 2.0f); CHECK(value(p, "gate.on") == 1.0f); CHECK_NEAR(value(p, "voice.tune"), 200.0, 0.1);
    clickTitle(*ed, drumfx::drums()[0].name);
    CHECK_NEAR(value(p, "voice.body"), 8.0, 1e-3); CHECK(value(p, "gate.on") == 0.0f); // edits are remembered
    p.undo(); CHECK(value(p, "drum.type") == 2.0f);
    std::function<juce::ComboBox*(juce::Component&)> find = [&](juce::Component& c) -> juce::ComboBox* {
        if (auto* b = dynamic_cast<juce::ComboBox*>(&c); b != nullptr && b->getTitle() == "Factory sounds") return b;
        for (auto* child : c.getChildren()) if (auto* b = find(*child)) return b;
        return nullptr;
    };
    auto* sounds = find(*ed); REQUIRE(sounds != nullptr);
    CHECK(sounds->getNumItems() == 22);
    int index = -1; for (int i = 0; i < sounds->getNumItems(); ++i) if (sounds->getItemText(i) == "Hybrid Sub Kit") index = i;
    REQUIRE(index >= 0);
    sounds->setSelectedItemIndex(index, juce::sendNotificationSync);
    CHECK(value(p, "drum.type") == 7.0f); CHECK(value(p, "layer.on") == 1.0f);
    p.undo(); CHECK(value(p, "drum.type") == 2.0f); CHECK(value(p, "layer.on") == 0.0f);
}

TEST("wrapper: vocal sounds load as one undo step and leave the key of the song alone") {
    NightrigProcessor p("nightrig.vocalfx");
    std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
    gesture(p, "song.key", 9.0f); gesture(p, "song.scale", 2.0f); gesture(p, "voice.air", 8.0f);
    clickTitle(*ed, vocalfx::voices()[7].name);
    CHECK(value(p, "voice.type") == 7.0f); CHECK(value(p, "tune.on") == 1.0f); CHECK(value(p, "song.key") == 9.0f);
    clickTitle(*ed, vocalfx::voices()[0].name);
    CHECK_NEAR(value(p, "voice.air"), 8.0, 1e-3); CHECK(value(p, "tune.on") == 0.0f); // edits are remembered
    std::function<juce::ComboBox*(juce::Component&)> find = [&](juce::Component& c) -> juce::ComboBox* {
        if (auto* b = dynamic_cast<juce::ComboBox*>(&c); b != nullptr && b->getTitle() == "Factory sounds") return b;
        for (auto* child : c.getChildren()) if (auto* b = find(*child)) return b;
        return nullptr;
    };
    auto* sounds = find(*ed); REQUIRE(sounds != nullptr);
    CHECK(sounds->getNumItems() == 25);
    int index = -1; for (int i = 0; i < sounds->getNumItems(); ++i) if (sounds->getItemText(i) == "Instant Choir") index = i;
    REQUIRE(index >= 0);
    sounds->setSelectedItemIndex(index, juce::sendNotificationSync);
    CHECK(value(p, "voice.type") == 5.0f); CHECK(value(p, "harmony.type") == 7.0f); CHECK(value(p, "song.key") == 9.0f); CHECK(value(p, "song.scale") == 2.0f);
    p.undo(); CHECK(value(p, "voice.type") == 0.0f); CHECK(value(p, "harmony.on") == 0.0f);
}

TEST("wrapper: choosing an instrument and an acoustic preset are one undo step each") {
    NightrigProcessor p("nightrig.acousticfx");
    std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
    gesture(p, "voice.warmth", 8.0f);
    clickTitle(*ed, acousticfx::instruments()[14].name);
    CHECK(value(p, "instrument.type") == 14.0f); CHECK(value(p, "ensemble.on") == 1.0f); CHECK(value(p, "ensemble.type") == 2.0f);
    clickTitle(*ed, acousticfx::instruments()[0].name);
    CHECK_NEAR(value(p, "voice.warmth"), 8.0, 1e-3); CHECK(value(p, "ensemble.on") == 0.0f); // edits are remembered
    p.undo(); CHECK(value(p, "instrument.type") == 14.0f);
    std::function<juce::ComboBox*(juce::Component&)> find = [&](juce::Component& c) -> juce::ComboBox* {
        if (auto* b = dynamic_cast<juce::ComboBox*>(&c); b != nullptr && b->getTitle() == "Factory sounds") return b;
        for (auto* child : c.getChildren()) if (auto* b = find(*child)) return b;
        return nullptr;
    };
    auto* sounds = find(*ed); REQUIRE(sounds != nullptr);
    CHECK(sounds->getNumItems() == 38);
    int index = -1; for (int i = 0; i < sounds->getNumItems(); ++i) if (sounds->getItemText(i) == "Talking Plunger") index = i;
    REQUIRE(index >= 0);
    sounds->setSelectedItemIndex(index, juce::sendNotificationSync);
    CHECK(value(p, "instrument.type") == 8.0f); CHECK(value(p, "mute.on") == 1.0f);
    p.undo(); CHECK(value(p, "instrument.type") == 14.0f); CHECK(value(p, "mute.on") == 0.0f);
}

TEST("wrapper: bass heads and factory sounds are one undo step each, heads remember their panel") {
    NightrigProcessor p("nightrig.bass");
    std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
    const auto pick = [&](int head) { const auto& n = bass::kBassNames[static_cast<size_t>(head)]; clickTitle(*ed, juce::String(n.make) + " " + n.model); };
    gesture(p, "amp.gain", 8.0f); gesture(p, "amp.deep", 1.0f);
    pick(5);
    CHECK(value(p, "amp.head") == 5.0f); CHECK(value(p, "amp.deep") == 0.0f); CHECK_NEAR(value(p, "amp.gain"), bass::headModels()[5].defaults[0], 1e-3);
    pick(2);
    CHECK_NEAR(value(p, "amp.gain"), 8.0, 1e-3); CHECK(value(p, "amp.deep") == 1.0f);
    p.undo(); CHECK(value(p, "amp.head") == 5.0f); CHECK(value(p, "amp.deep") == 0.0f);
    std::function<juce::ComboBox*(juce::Component&)> find = [&](juce::Component& c) -> juce::ComboBox* {
        if (auto* b = dynamic_cast<juce::ComboBox*>(&c); b != nullptr && b->getTitle() == "Factory sounds") return b;
        for (auto* child : c.getChildren()) if (auto* b = find(*child)) return b;
        return nullptr;
    };
    auto* sounds = find(*ed); REQUIRE(sounds != nullptr);
    CHECK(sounds->getNumItems() == 28);
    int index = -1; for (int i = 0; i < sounds->getNumItems(); ++i) if (sounds->getItemText(i) == "Synth Bass Saw") index = i;
    REQUIRE(index >= 0);
    sounds->setSelectedItemIndex(index, juce::sendNotificationSync);
    CHECK(value(p, "amp.head") == 6.0f); CHECK(value(p, "synth.on") == 1.0f);
    p.undo(); CHECK(value(p, "amp.head") == 5.0f); CHECK(value(p, "synth.on") == 0.0f);
}

TEST("wrapper: bass loads and restores a user cabinet") {
    const auto file = writeIr("nightrig_bass_ir.wav", 60.0f);
    NightrigProcessor p("nightrig.bass"), q("nightrig.bass");
    CHECK(p.loadIrUndoable(file));
    CHECK(value(p, "cab.type") == static_cast<float>(bass::NightrigBass::kCabUser));
    CHECK(q.loadStateText(p.saveStateText())); CHECK(q.irLoaded() && q.irFile() == file);
    p.undo(); CHECK(value(p, "cab.type") == 0.0f);
    file.deleteFile();
}

TEST("wrapper: chopping follows the song position of the host") {
    struct Head : juce::AudioPlayHead {
        double beat = 0.0;
        juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm(100.0); i.setPpqPosition(beat); i.setIsPlaying(true); return i; }
    } head;
    NightrigProcessor p("nightrig.keysfx");
    const auto set = [&p](const char* id, float v) { auto* q = p.parameterFor(id); q->setValueNotifyingHost(q->convertTo0to1(v)); };
    for (const char* id : { "reverb.on", "voice.strings" }) set(id, 0.0f);
    set("voice.tone", 5.0f); set("chop.on", 1.0f); set("chop.rate", 1.0f); set("chop.shape", 10.0f);
    p.setPlayHead(&head); p.prepareToPlay(48000.0, 480);
    juce::MidiBuffer midi; std::vector<float> level;
    for (int b = 0; b < 120; ++b) { // two beats of 28800 samples
        head.beat = 0.5 + b * 480 * 100.0 / (60.0 * 48000.0);
        juce::AudioBuffer<float> a(p.getTotalNumInputChannels(), 480); for (int c = 0; c < a.getNumChannels(); ++c) for (int i = 0; i < 480; ++i) a.setSample(c, i, 0.1f * static_cast<float>(std::sin(kTwoPi * 500.0 * i / 48000.0)));
        p.processBlock(a, midi); level.push_back(a.getMagnitude(0, 0, 480));
    }
    CHECK(level[25] < 0.001f);  // second half of the beat
    CHECK(level[40] > 0.09f);   // the next beat began at block 30
    CHECK(level[85] < 0.001f); CHECK(level[100] > 0.09f);
    p.setPlayHead(nullptr); p.releaseResources();
}

TEST("wrapper: arrow-key edits are undoable") {
    for (const char* id : { "nightrig.amp", "nightrig.eq" }) {
        NightrigProcessor p(id);
        std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
        std::function<juce::Slider*(juce::Component&)> find = [&](juce::Component& c) -> juce::Slider* {
            if (auto* s = dynamic_cast<juce::Slider*>(&c); s != nullptr && s->isVisible() && s->getTitle().containsIgnoreCase("gain")) return s;
            for (auto* child : c.getChildren()) if (auto* s = find(*child)) return s;
            return nullptr;
        };
        auto* slider = find(*ed);
        if (slider == nullptr) { clickHead(*ed, 5); slider = find(*ed); }
        REQUIRE(slider != nullptr);
        const double before = slider->getValue();
        p.undoManager().beginNewTransaction();
        slider->keyPressed(juce::KeyPress(juce::KeyPress::upKey));
        CHECK(slider->getValue() > before);
        const double after = slider->getValue();
        p.undo(); CHECK_NEAR(slider->getValue(), before, 1e-3);
        p.redo(); CHECK_NEAR(slider->getValue(), after, 1e-3);
    }
}

TEST("wrapper: host bypass uses the latency-compensated bypass") {
    for (const char* id : { "nightrig.amp", "nightrig.eq", "nightrig.keysfx", "nightrig.drumfx", "nightrig.vocalfx", "nightrig.bass", "nightrig.acousticfx" }) {
        NightrigProcessor p(id);
        REQUIRE(p.getBypassParameter() != nullptr);
        CHECK(p.getBypassParameter() == p.parameterFor("bypass"));
        p.getBypassParameter()->setValueNotifyingHost(1.0f);
        p.prepareToPlay(48000.0, 256);
        juce::AudioBuffer<float> b(p.getTotalNumInputChannels(), 256); b.clear(); b.setSample(0, 10, 1.0f);
        juce::MidiBuffer midi; p.processBlock(b, midi);
        CHECK(b.getSample(0, 10 + p.getLatencySamples()) == 1.0f);
        p.releaseResources();
    }
}

TEST("wrapper: offline renders with cabinet automation are bit-identical") {
    auto bounce = [] {
        NightrigProcessor p("nightrig.amp");
        p.setNonRealtime(true); p.prepareToPlay(48000.0, 512);
        std::vector<float> out; juce::MidiBuffer midi;
        for (int block = 0; block < 60; ++block) {
            if (block == 10) p.parameterFor("cab.type")->setValueNotifyingHost(p.parameterFor("cab.type")->convertTo0to1(7.0f));
            if (block > 20) p.parameterFor("cab.position")->setValueNotifyingHost(static_cast<float>(block) / 60.0f);
            juce::AudioBuffer<float> b(2, 512);
            for (int i = 0; i < 512; ++i) for (int c = 0; c < 2; ++c) b.setSample(c, i, 0.1f * static_cast<float>(std::sin(kTwoPi * 220.0 * (block * 512 + i) / 48000.0)));
            p.processBlock(b, midi);
            out.insert(out.end(), b.getReadPointer(1), b.getReadPointer(1) + 512);
        }
        p.releaseResources();
        return out;
    };
    const auto first = bounce();
    CHECK(first == bounce()); CHECK(first == bounce());
}

TEST("wrapper: user IR follows the state and survives a failed load") {
    const auto a = writeIr("nightrig-test-a.wav", 60.0f);
    const auto broken = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("nightrig-test-broken.wav");
    broken.replaceWithText("not audio");
    NightrigProcessor p("nightrig.amp");
    const auto without = p.saveStateText();
    CHECK(p.loadIrUndoable(a)); CHECK(p.irLoaded()); CHECK(value(p, "cab.type") == static_cast<float>(amp::NightrigAmp::kCabUser));
    CHECK(!p.loadIrUndoable(broken)); CHECK(p.irLoaded()); CHECK(p.irFile() == a);
    const auto with = p.saveStateText();
    p.undo(); CHECK(p.irFile() == juce::File()); CHECK(value(p, "cab.type") == 0.0f);
    CHECK(p.loadStateText(with)); CHECK(p.irLoaded());
    CHECK(p.loadStateText(without)); CHECK(!p.irLoaded()); CHECK(p.irFile() == juce::File());
    a.deleteFile();
    CHECK(p.loadStateText(with)); CHECK(!p.irLoaded()); CHECK(p.irFile() == a); // missing: path kept
    broken.deleteFile();
}

TEST("wrapper: a mono track gets a stereo room") {
    NightrigProcessor p("nightrig.amp");
    juce::AudioProcessor::BusesLayout l; l.inputBuses.add(juce::AudioChannelSet::mono()); l.outputBuses.add(juce::AudioChannelSet::stereo());
    REQUIRE(p.setBusesLayout(l));
    p.parameterFor("cab.room")->setValueNotifyingHost(1.0f);
    p.prepareToPlay(48000.0, 512);
    juce::MidiBuffer midi; double left = 0.0, side = 0.0;
    for (int block = 0; block < 30; ++block) {
        juce::AudioBuffer<float> b(2, 512); b.clear();
        for (int i = 0; i < 512; ++i) b.setSample(0, i, 0.1f * static_cast<float>(std::sin(kTwoPi * 330.0 * (block * 512 + i) / 48000.0)));
        p.processBlock(b, midi);
        for (int i = 0; i < 512; ++i) { left += std::fabs(b.getSample(0, i)); side += std::fabs(b.getSample(0, i) - b.getSample(1, i)); }
    }
    p.releaseResources();
    CHECK(left > 1.0); CHECK(side > 0.01 * left);
}

static juce::File writeWav(const char* name, const juce::AudioBuffer<float>& b, double rate = 48000.0) {
    const auto f = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile(name);
    f.deleteFile();
    juce::WavAudioFormat wav;
    auto stream = f.createOutputStream();
    std::unique_ptr<juce::AudioFormatWriter> w(wav.createWriterFor(stream.get(), rate, static_cast<unsigned int>(b.getNumChannels()), 24, {}, 0));
    CHECK(w != nullptr);
    if (w) { stream.release(); w->writeFromAudioSampleBuffer(b, 0, b.getNumSamples()); }
    return f;
}

TEST("wrapper: IR files with a silent side, silence or a damaged header (NR2-05)") {
    juce::AudioBuffer<float> b(2, 2000); b.clear();
    const auto silent = writeWav("nightrig-test-silent.wav", b);
    const auto many = writeWav("nightrig-test-many.wav", juce::AudioBuffer<float>(12, 64));
    for (int i = 0; i < 2000; ++i) b.setSample(1, i, 0.5f * std::exp(-static_cast<float>(i) / 60.0f));
    const auto right = writeWav("nightrig-test-right.wav", b);
    const auto damaged = right.getSiblingFile("nightrig-test-damaged.wav");
    for (const char* id : { "nightrig.amp", "nightrig.bass" }) {
        NightrigProcessor p(id);
        CHECK(p.loadIrUndoable(right));
        p.prepareToPlay(48000.0, 512);
        juce::MidiBuffer midi; float level = 0.0f;
        for (int block = 0; block < 20; ++block) {
            juce::AudioBuffer<float> a(2, 512);
            for (int i = 0; i < 512; ++i) for (int c = 0; c < 2; ++c) a.setSample(c, i, 0.1f * static_cast<float>(std::sin(kTwoPi * 330.0 * (block * 512 + i) / 48000.0)));
            p.processBlock(a, midi); level = a.getMagnitude(0, 0, 512);
        }
        CHECK(level > 0.01f);
        CHECK(!p.loadIrUndoable(silent)); CHECK(p.irLoaded()); CHECK(p.irFile() == right);
        CHECK(!p.loadIrUndoable(many));
        juce::MemoryBlock bytes; CHECK(right.loadFileAsData(bytes));
        const auto fmt = [&] { for (size_t i = 0; i + 4 < bytes.getSize(); ++i) if (std::memcmp(static_cast<const char*>(bytes.getData()) + i, "fmt ", 4) == 0) return i + 8; return size_t(0); }();
        REQUIRE(fmt > 0);
        for (auto [offset, value, size] : { std::tuple{ size_t(2), 0xFFFFFFFFu, size_t(2) }, { size_t(4), 0x7FFFFFFFu, size_t(4) }, { size_t(4), 0u, size_t(4) } }) {
            auto copy = bytes; std::memcpy(static_cast<char*>(copy.getData()) + fmt + offset, &value, size);
            CHECK(damaged.replaceWithData(copy.getData(), copy.getSize()));
            CHECK(!p.loadIrUndoable(damaged)); CHECK(p.irFile() == right);
        }
        p.releaseResources();
    }
    for (const auto& f : { silent, many, right, damaged }) f.deleteFile();
}

TEST("wrapper: remembered keyboards, drums, voices, bass heads and acoustic instruments survive closing the editor and the project (NR2-10)") {
    struct Case { const char *id, *type, *knob; juce::String first, second; };
    const auto bassHead = [](size_t head) { const auto& n = bass::kBassNames[head]; return juce::String(n.make) + " " + n.model; };
    for (const auto& c : { Case{ "nightrig.keysfx", "keys.type", "voice.body", keysfx::keyboards()[0].name, keysfx::keyboards()[4].name },
                           Case{ "nightrig.drumfx", "drum.type", "voice.body", drumfx::drums()[0].name, drumfx::drums()[2].name },
                           Case{ "nightrig.vocalfx", "voice.type", "voice.chest", vocalfx::voices()[0].name, vocalfx::voices()[2].name },
                           Case{ "nightrig.bass", "amp.head", "amp.gain", bassHead(2), bassHead(6) },
                           Case{ "nightrig.acousticfx", "instrument.type", "voice.warmth", acousticfx::instruments()[0].name, acousticfx::instruments()[5].name } }) {
        NightrigProcessor p(c.id);
        gesture(p, c.knob, 8.25f);
        { std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor()); clickTitle(*ed, c.second); }
        CHECK(std::fabs(value(p, c.knob) - 8.25f) > 0.1f);
        gesture(p, c.knob, 1.5f);
        CHECK(p.saveStateText().find("memory.") == std::string::npos); // presets carry one sound only
        juce::MemoryBlock project; p.getStateInformation(project);
        { std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor()); clickTitle(*ed, c.first); }
        CHECK_NEAR(value(p, c.knob), 8.25, 1e-3);

        NightrigProcessor q(c.id); q.setStateInformation(project.getData(), static_cast<int>(project.getSize()));
        CHECK_NEAR(value(q, c.knob), 1.5, 1e-3);
        std::unique_ptr<juce::AudioProcessorEditor> ed(q.createEditor());
        clickTitle(*ed, c.first); CHECK_NEAR(value(q, c.knob), 8.25, 1e-3);
        clickTitle(*ed, c.second); CHECK_NEAR(value(q, c.knob), 1.5, 1e-3);
        NightrigProcessor fresh(c.id); juce::MemoryBlock empty; fresh.getStateInformation(empty);
        q.setStateInformation(empty.getData(), static_cast<int>(empty.getSize())); // another project: nothing left over
        clickTitle(*ed, c.second); CHECK(std::fabs(value(q, c.knob) - 1.5f) > 0.1f);
        // Automation of the type changes the voice only, not the other settings.
        gesture(q, c.knob, 7.75f); auto* type = q.parameterFor(c.type); type->setValueNotifyingHost(type->convertTo0to1(1.0f));
        CHECK_NEAR(value(q, c.knob), 7.75, 1e-3);
    }
}

/** Stands in for a module whose background work is slow. */
struct SlowModule : Module {
    ParameterStore store{ std::vector<ParamSpec>{ ParamSpec::boolean("bypass", 4, "Bypass", false) } };
    std::atomic<int> updates{ 0 }, overlaps{ 0 };
    std::atomic<bool> updating{ false }, preparing{ false };
    int workMs = 0; double interval = 0.0;
    std::string moduleId() const override { return "test.slow"; }
    std::string displayName() const override { return "Slow"; }
    int stateVersion() const override { return 1; }
    ParameterStore& params() noexcept override { return store; }
    void prepare(double, int, int) override { preparing = true; if (updating) ++overlaps; juce::Thread::sleep(5); if (updating) ++overlaps; preparing = false; }
    void reset() noexcept override {}
    void process(ProcessContext&) noexcept override {}
    int latencySamples() const noexcept override { return 0; }
    double tailSeconds() const noexcept override { return 0.0; }
    double updateIntervalSeconds() const noexcept override { return interval; }
    bool updateNonRealtime() override {
        updating = true; if (preparing) ++overlaps;
        juce::Thread::sleep(workMs);
        if (preparing) ++overlaps;
        updating = false; ++updates; return true;
    }
};

TEST("wrapper: prepare and closing wait for slow background work (NR2-06)") {
    auto module = std::make_unique<SlowModule>(); auto* m = module.get(); m->workMs = 2600; // longer than the old limit of 2 s
    NightrigProcessor p(std::move(module));
    p.prepareToPlay(48000.0, 256);
    while (!m->updating) juce::Thread::sleep(1);
    p.prepareToPlay(96000.0, 256);
    CHECK(m->updates >= 1); CHECK(m->overlaps == 0);
    m->workMs = 1;
}

TEST("wrapper: background work is limited to the rate the module asks for (NR2-07)") {
    auto module = std::make_unique<SlowModule>(); auto* m = module.get(); m->interval = 0.1;
    NightrigProcessor p(std::move(module));
    p.prepareToPlay(48000.0, 256);
    const auto start = juce::Time::getMillisecondCounterHiRes();
    juce::Thread::sleep(1000);
    const int updates = m->updates; // read first: a busy machine can sleep much longer
    const double seconds = (juce::Time::getMillisecondCounterHiRes() - start) * 0.001;
    CHECK_MSG(updates >= 4 && updates <= seconds / 0.1 + 2.0, std::to_string(updates) + " in " + std::to_string(seconds) + " s");
    CHECK(createModule("nightrig.amp")->updateIntervalSeconds() >= 0.1);
}

int main() {
    const juce::ScopedJuceInitialiser_GUI gui;
    int failed = 0;
    for (auto& c : nrtest::registry()) {
        nrtest::currentFailed() = false;
        c.fn();
        std::printf("[%s] %s\n", nrtest::currentFailed() ? "FAIL" : " ok ", c.name.c_str());
        failed += nrtest::currentFailed() ? 1 : 0;
    }
    return failed == 0 ? 0 : 1;
}

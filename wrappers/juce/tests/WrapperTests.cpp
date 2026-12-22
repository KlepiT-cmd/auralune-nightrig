// JUCE wrapper tests (NR-02, NR-03, NR-04). Target nightrig_wrapper_tests,
// built with -DNIGHTRIG_BUILD_PLUGINS=ON -DNIGHTRIG_BUILD_WRAPPER_TESTS=ON.
// No DAW needed: the processor is driven directly, a listener stands in for the host.
#include "NightrigProcessor.h"
#include "nightrig/eq/NightrigEq.h"

#include <juce_events/juce_events.h>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <thread>

using nightrig::juce_wrapper::NightrigProcessor;

static int gFailures = 0;
#define EXPECT(cond, msg) do { if (!(cond)) { ++gFailures; std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, msg); } } while (0)

static void setParam(NightrigProcessor& p, const char* id, float plain) {
    auto* prm = p.parameterFor(id);
    prm->setValueNotifyingHost(prm->convertTo0to1(plain));
}
static float getParam(NightrigProcessor& p, const char* id) {
    auto* prm = p.parameterFor(id);
    return prm->convertFrom0to1(prm->getValue());
}

// ---------------------------------------------------------------- NR-02
// External sidechain drives a dynamic band: a loud sidechain at the band
// frequency must pull the main signal down, mono and stereo sidechain alike.
static double sidechainRun(int scChannels, float scAmp) {
    NightrigProcessor p(nightrig::eq::NightrigEq::kModuleId);
    auto layout = p.getBusesLayout();
    layout.inputBuses.getReference(1) = scChannels == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo();
    if (!p.setBusesLayout(layout)) return -1.0;
    setParam(p, "b4.on", 1); setParam(p, "b4.freq", 1000); setParam(p, "b4.gain", 0);
    setParam(p, "b4.dyn", 1); setParam(p, "b4.dyn.thr", -40); setParam(p, "b4.dyn.range", -12);
    setParam(p, "b4.dyn.ratio", 20); setParam(p, "b4.dyn.src", 1);
    const int block = 256, total = 48000;
    p.prepareToPlay(48000.0, block);
    juce::AudioBuffer<float> buf(p.getTotalNumInputChannels(), block);
    juce::MidiBuffer midi;
    double sum = 0.0; int count = 0;
    for (int pos = 0; pos < total; pos += block) {
        for (int i = 0; i < block; ++i) {
            const float s = std::sin(2.0f * 3.14159265f * 1000.0f * static_cast<float>(pos + i) / 48000.0f);
            buf.setSample(0, i, 0.1f * s); buf.setSample(1, i, 0.1f * s);           // main
            for (int c = 2; c < buf.getNumChannels(); ++c) buf.setSample(c, i, scAmp * s); // sidechain
        }
        p.processBlock(buf, midi);
        if (pos >= total / 2) { for (int i = 0; i < block; ++i) sum += buf.getSample(0, i) * buf.getSample(0, i); count += block; }
    }
    p.releaseResources();
    return std::sqrt(sum / count);
}

static void testSidechain() {
    std::printf("NR-02 sidechain mono/stereo\n");
    for (int ch : { 1, 2 }) {
        const double quiet = sidechainRun(ch, 0.0f), loud = sidechainRun(ch, 0.9f);
        EXPECT(quiet > 0.0 && loud > 0.0, "sidechain layout accepted");
        const double db = 20.0 * std::log10(loud / quiet);
        char msg[128]; std::snprintf(msg, sizeof msg, "%d-ch sidechain reduces the band: %.2f dB", ch, db);
        EXPECT(db < -6.0, msg);
    }
}

// ---------------------------------------------------------------- NR-03
struct LatencyListener : juce::AudioProcessorListener {
    std::thread::id audioThread;
    std::atomic<int> calls{0}, onAudioThread{0};
    void audioProcessorParameterChanged(juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged(juce::AudioProcessor*, const ChangeDetails& d) override {
        if (!d.latencyChanged) return;
        ++calls;
        if (std::this_thread::get_id() == audioThread) ++onAudioThread;
    }
};

static void testLatencyThread() {
    std::printf("NR-03 latency reported off the audio thread, both directions\n");
    NightrigProcessor p(nightrig::eq::NightrigEq::kModuleId);
    LatencyListener l;
    p.addListener(&l);
    setParam(p, "eq.phase", 1); setParam(p, "quality", 0);
    p.prepareToPlay(48000.0, 256);
    const int ecoLat = nightrig::eq::kLinearBlock + nightrig::eq::linearKernelLength(nightrig::QualityMode::Eco) / 2;
    const int ultraLat = nightrig::eq::kLinearBlock + nightrig::eq::linearKernelLength(nightrig::QualityMode::Ultra) / 2;
    EXPECT(p.getLatencySamples() == ecoLat, "latency after prepare");

    auto runAudio = [&](int blocks) {
        std::atomic<bool> done{false};
        std::thread t([&] {
            l.audioThread = std::this_thread::get_id();
            juce::AudioBuffer<float> buf(p.getTotalNumInputChannels(), 256);
            buf.clear();
            juce::MidiBuffer midi;
            for (int b = 0; b < blocks; ++b) {
                p.processBlock(buf, midi);
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            done = true;
        });
        while (!done) juce::MessageManager::getInstance()->runDispatchLoopUntil(10); // timer keeps running
        t.join();
        juce::MessageManager::getInstance()->runDispatchLoopUntil(200);
    };

    setParam(p, "quality", 2);
    runAudio(120); // ~30k samples: warm + crossfade done
    EXPECT(p.getLatencySamples() == ultraLat, "host told Eco -> Ultra latency");
    setParam(p, "quality", 0);
    runAudio(120);
    EXPECT(p.getLatencySamples() == ecoLat, "host told Ultra -> Eco latency");
    EXPECT(l.calls.load() >= 2, "listener notified for both changes");
    EXPECT(l.onAudioThread.load() == 0, "never notified on the audio thread");
    p.removeListener(&l);
    p.releaseResources();
}

// ---------------------------------------------------------------- NR-04
static void testStateWithoutAudio() {
    std::printf("NR-04 save right after load, no processBlock in between\n");
    NightrigProcessor p(nightrig::eq::NightrigEq::kModuleId);
    p.prepareToPlay(48000.0, 256);
    setParam(p, "b4.gain", 3.0f);
    const auto stateA = p.saveStateText();
    setParam(p, "b4.gain", 7.0f);
    const auto stateB = p.saveStateText();
    EXPECT(stateA != stateB, "save reflects a host parameter change without audio");

    EXPECT(p.loadStateText(stateA), "load A");
    EXPECT(p.loadStateText(stateB), "load B");
    // project save (host) ...
    juce::MemoryBlock mb;
    p.getStateInformation(mb);
    NightrigProcessor q(nightrig::eq::NightrigEq::kModuleId);
    q.setStateInformation(mb.getData(), static_cast<int>(mb.getSize()));
    EXPECT(std::fabs(getParam(q, "b4.gain") - 7.0f) < 1e-4f, "project save keeps the second loaded state");
    // ... preset / A-B text
    NightrigProcessor r(nightrig::eq::NightrigEq::kModuleId);
    EXPECT(r.loadStateText(p.saveStateText()), "reload preset text");
    EXPECT(std::fabs(getParam(r, "b4.gain") - 7.0f) < 1e-4f, "preset / A-B text keeps the second loaded state");
    p.releaseResources();
}

int main() {
    juce::ScopedJuceInitialiser_GUI juce;
    testSidechain();
    testLatencyThread();
    testStateWithoutAudio();
    std::printf(gFailures == 0 ? "wrapper tests: all passed\n" : "wrapper tests: %d failure(s)\n", gFailures);
    return gFailures == 0 ? 0 : 1;
}

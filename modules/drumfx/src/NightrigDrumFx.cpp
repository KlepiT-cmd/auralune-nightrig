#include "nightrig/drumfx/NightrigDrumFx.h"
#include <algorithm>
#include <cmath>

namespace nightrig::drumfx {

static constexpr const char* kVoiceIds[kNumVoiceKnobs] = { "voice.tune", "voice.body", "voice.attack", "voice.sustain", "voice.tone", "voice.width" };
const char* NightrigDrumFx::voiceKnobId(int knob) noexcept { return kVoiceIds[knob]; }

static constexpr double kSliceBeats[] = { 2.0, 1.0, 0.5, 1.0 / 3.0, 0.25, 0.125 };
static constexpr double kEchoBeats[] = { 0.0, 1.0, 0.75, 0.5, 1.0 / 3.0, 0.25 }; // 0 = use the Time knob
static constexpr double kFallbackBpm = 120.0; // no host tempo: as the chop does

struct Space { pedals::ReverbType type; bool gated; };
static constexpr Space kSpaces[] = { { pedals::ReverbType::Spring, false }, { pedals::ReverbType::Room, false }, { pedals::ReverbType::Plate, false },
                                     { pedals::ReverbType::Hall, false }, { pedals::ReverbType::Room, true }, { pedals::ReverbType::Plate, true } };

// IDs and numeric IDs are STABLE FOREVER (CLAUDE.md §6). New drums and types are appended.
// "def" is the neutral value; makeSpecs() then applies the first drum's starter settings.
static std::vector<ParamSpec> neutralSpecs() {
    std::vector<ParamSpec> s;
    std::vector<std::string> names, drives;
    for (const auto& d : drums()) names.emplace_back(d.name);
    for (const auto& d : drumDriveModels()) drives.emplace_back(d.name);
    const auto knob = [&s](const char* id, int num, const char* name, float def) { s.push_back(ParamSpec::floating(id, num, name, 0.0f, 10.0f, def)); };
    const auto on = [&s](const char* id, int num, const char* name) { s.push_back(ParamSpec::boolean(id, num, name, false)); };
    const auto range = [&s](const char* id, int num, const char* name, float lo, float hi, float def, const char* unit, bool log) { s.push_back(ParamSpec::floating(id, num, name, lo, hi, def, unit, log)); };
    const auto pick = [&s](const char* id, int num, const char* name, std::vector<std::string> c, int def) { s.push_back(ParamSpec::choice(id, num, name, std::move(c), def)); };

    pick("quality", 3, "Quality", { "Eco", "Normal", "Ultra" }, 1);
    on("bypass", 4, "Bypass"); on("delta", 5, "Delta Listen"); on("match", 6, "Loudness Match");
    pick("drum.type", 10, "Drum", names, 0);
    range("voice.tune", 20, "Tune", 30.0f, 1000.0f, 100.0f, "Hz", true);
    knob("voice.body", 21, "Body", 5.0f); knob("voice.attack", 22, "Attack", 5.0f); knob("voice.sustain", 23, "Sustain", 5.0f);
    knob("voice.tone", 24, "Tone", 5.0f); knob("voice.width", 25, "Width", 5.0f);
    range("in.gain", 50, "Input Trim", -24.0f, 24.0f, 0.0f, "dB", false);
    range("out.gain", 70, "Output Gain", -24.0f, 24.0f, 0.0f, "dB", false);
    on("gate.on", 100, "Gate On");
    range("gate.threshold", 101, "Gate Threshold", -60.0f, 0.0f, -30.0f, "dB", false); range("gate.hold", 102, "Gate Hold", 5.0f, 500.0f, 60.0f, "ms", true);
    range("gate.release", 103, "Gate Release", 10.0f, 1000.0f, 120.0f, "ms", true); range("gate.range", 104, "Gate Range", 0.0f, 80.0f, 60.0f, "dB", false);
    on("comp.on", 110, "Compressor On"); knob("comp.squash", 111, "Compressor Squash", 4.0f);
    range("comp.attack", 112, "Compressor Attack", 0.1f, 50.0f, 12.0f, "ms", true); range("comp.release", 113, "Compressor Release", 20.0f, 600.0f, 120.0f, "ms", true);
    knob("comp.mix", 114, "Compressor Mix", 10.0f); knob("comp.level", 115, "Compressor Level", 5.0f);
    on("drive.on", 120, "Drive On"); pick("drive.type", 121, "Drive Type", drives, 0);
    knob("drive.gain", 122, "Drive Amount", 4.0f); knob("drive.tone", 123, "Drive Tone", 8.0f); knob("drive.level", 124, "Drive Level", 5.0f); knob("drive.mix", 125, "Drive Mix", 10.0f);
    on("layer.on", 130, "Layer On");
    pick("layer.type", 131, "Layer Sound", { "Sub Boom", "Kick Punch", "Snare Crack", "Clap", "Long Bass", "Electro Tom" }, 0); // order of HitSound
    pick("layer.focus", 132, "Layer Listens To", { "All hits", "Kick", "Snare" }, 0); // order of HitFocus
    knob("layer.sense", 133, "Layer Sensitivity", 6.0f); range("layer.tune", 134, "Layer Tune", -24.0f, 24.0f, 0.0f, "st", false);
    range("layer.decay", 135, "Layer Decay", 30.0f, 3000.0f, 300.0f, "ms", true); knob("layer.level", 136, "Layer Level", 5.0f);
    knob("layer.direct", 137, "Layer Original Drum", 10.0f); // what stays of the track itself while the layer is on
    on("lofi.on", 140, "Lo-Fi On"); range("lofi.bits", 141, "Lo-Fi Bits", 2.0f, 16.0f, 10.0f, "bit", false);
    range("lofi.rate", 142, "Lo-Fi Rate", 1000.0f, 48000.0f, 22050.0f, "Hz", true); knob("lofi.mix", 143, "Lo-Fi Mix", 10.0f);
    on("chop.on", 150, "Chop On"); pick("chop.type", 151, "Chop Type", { "Pulse", "Reverse", "Stutter", "Scratch" }, 2); // order of pedals::ChopType
    pick("chop.rate", 152, "Chop Slice", { "1/2", "1/4", "1/8", "1/8T", "1/16", "1/32" }, 2); // kSliceBeats
    knob("chop.shape", 153, "Chop Shape", 5.0f); knob("chop.mix", 154, "Chop Mix", 10.0f);
    on("mod.on", 160, "Modulation On");
    pick("mod.type", 161, "Modulation Type", { "Chorus", "Flanger", "Phaser", "Tremolo", "Stereo Tremolo", "Scanner Vibrato" }, 1); // order of pedals::ModType
    range("mod.rate", 162, "Modulation Rate", 0.05f, 12.0f, 0.3f, "Hz", true); knob("mod.depth", 163, "Modulation Depth", 6.0f); knob("mod.mix", 164, "Modulation Mix", 6.0f);
    on("delay.on", 170, "Delay On"); range("delay.time", 171, "Delay Time", 20.0f, 1500.0f, 250.0f, "ms", true);
    pick("delay.sync", 172, "Delay Sync", { "Free", "1/4", "1/8 dotted", "1/8", "1/8T", "1/16" }, 0); // kEchoBeats
    knob("delay.feedback", 173, "Delay Feedback", 3.0f); knob("delay.tone", 174, "Delay Tone", 5.0f); knob("delay.mix", 175, "Delay Mix", 2.0f);
    pick("delay.mode", 176, "Delay Mode", { "Stereo", "Ping-Pong" }, 0);
    on("reverb.on", 180, "Reverb On"); pick("reverb.type", 181, "Reverb Type", { "Spring", "Room", "Plate", "Hall", "Gated Room", "Gated Plate" }, 1); // kSpaces
    range("reverb.decay", 182, "Reverb Decay", 0.2f, 8.0f, 0.8f, "s", true); knob("reverb.tone", 183, "Reverb Tone", 5.0f);
    range("reverb.hold", 184, "Reverb Gate Hold", 40.0f, 1000.0f, 220.0f, "ms", true); knob("reverb.mix", 185, "Reverb Mix", 2.0f);
    return s;
}

std::vector<std::pair<std::string, float>> NightrigDrumFx::starterSettings(int drum) {
    std::vector<std::pair<std::string, float>> out;
    const auto& starter = drums()[static_cast<size_t>(drum)].starter;
    for (const auto& s : neutralSpecs()) {
        if (s.numericId < 10 || s.id == "in.gain" || s.id == "out.gain") continue;
        float v = s.id == "drum.type" ? static_cast<float>(drum) : s.def;
        for (const auto& [id, value] : starter) if (s.id == id) v = value;
        out.emplace_back(s.id, v);
    }
    return out;
}

std::vector<ParamSpec> NightrigDrumFx::makeSpecs() {
    auto specs = neutralSpecs();
    for (const auto& [id, v] : starterSettings(0))
        for (auto& s : specs) if (s.id == id) s.def = v;
    return specs;
}

NightrigDrumFx::NightrigDrumFx() : params_(makeSpecs()), drive_(drumDriveModels().data(), kNumDrumDrives) {
    auto at = [this](const char* id) { return params_.indexOf(id); };
    idx_.drum = at("drum.type"); idx_.inGain = at("in.gain"); idx_.outGain = at("out.gain");
    idx_.quality = at("quality"); idx_.bypass = at("bypass"); idx_.delta = at("delta"); idx_.match = at("match");
    for (int k = 0; k < kNumVoiceKnobs; ++k) idx_.voice[static_cast<size_t>(k)] = at(kVoiceIds[k]);
    idx_.gateOn = at("gate.on"); idx_.gateThreshold = at("gate.threshold"); idx_.gateHold = at("gate.hold"); idx_.gateRelease = at("gate.release"); idx_.gateRange = at("gate.range");
    idx_.compOn = at("comp.on"); idx_.compSquash = at("comp.squash"); idx_.compAttack = at("comp.attack"); idx_.compRelease = at("comp.release"); idx_.compMix = at("comp.mix"); idx_.compLevel = at("comp.level");
    idx_.driveOn = at("drive.on"); idx_.driveType = at("drive.type"); idx_.driveGain = at("drive.gain"); idx_.driveTone = at("drive.tone"); idx_.driveLevel = at("drive.level"); idx_.driveMix = at("drive.mix");
    idx_.layerOn = at("layer.on"); idx_.layerType = at("layer.type"); idx_.layerFocus = at("layer.focus"); idx_.layerSense = at("layer.sense");
    idx_.layerTune = at("layer.tune"); idx_.layerDecay = at("layer.decay"); idx_.layerLevel = at("layer.level"); idx_.layerDirect = at("layer.direct");
    idx_.lofiOn = at("lofi.on"); idx_.lofiBits = at("lofi.bits"); idx_.lofiRate = at("lofi.rate"); idx_.lofiMix = at("lofi.mix");
    idx_.chopOn = at("chop.on"); idx_.chopType = at("chop.type"); idx_.chopRate = at("chop.rate"); idx_.chopShape = at("chop.shape"); idx_.chopMix = at("chop.mix");
    idx_.modOn = at("mod.on"); idx_.modType = at("mod.type"); idx_.modRate = at("mod.rate"); idx_.modDepth = at("mod.depth"); idx_.modMix = at("mod.mix");
    idx_.delayOn = at("delay.on"); idx_.delayTime = at("delay.time"); idx_.delaySync = at("delay.sync"); idx_.delayFeedback = at("delay.feedback"); idx_.delayTone = at("delay.tone");
    idx_.delayMix = at("delay.mix"); idx_.delayMode = at("delay.mode");
    idx_.reverbOn = at("reverb.on"); idx_.reverbType = at("reverb.type"); idx_.reverbDecay = at("reverb.decay"); idx_.reverbTone = at("reverb.tone"); idx_.reverbHold = at("reverb.hold"); idx_.reverbMix = at("reverb.mix");
}

double NightrigDrumFx::delaySeconds(double bpm) const noexcept {
    const double beats = kEchoBeats[params_.getInt(idx_.delaySync)];
    if (beats <= 0.0) return params_.get(idx_.delayTime) * 0.001;
    double t = beats * 60.0 / (bpm > 0.001 ? bpm : kFallbackBpm);
    while (t > pedals::Delay::kMaxSeconds) t *= 0.5; // very slow songs: stay on the grid
    return t;
}

pedals::DriveSection::Settings NightrigDrumFx::driveSettings() const noexcept {
    return { params_.getInt(idx_.driveType), params_.get(idx_.driveGain), params_.get(idx_.driveTone), params_.get(idx_.driveLevel), params_.get(idx_.driveMix) * 0.1 };
}

double NightrigDrumFx::tailSeconds() const noexcept {
    double tail = 0.13; // drive filters at full gain, flanger and the spread of the reverb
    // The voices stop at -80 dB. One that is playing keeps the Decay it was hit with, whatever the knob says now.
    tail += std::max(params_.getBool(idx_.layerOn) ? 1.4 * params_.get(idx_.layerDecay) * 0.001 : 0.0, layerRinging_.load(std::memory_order_relaxed));
    if (params_.getBool(idx_.chopOn)) // the slice before, at the slowest tempo
        tail += 2.0 * kSliceBeats[params_.getInt(idx_.chopRate)] * 60.0 / pedals::Chopper::kMinBpm;
    if (params_.getBool(idx_.delayOn) || delayRinging_.load(std::memory_order_relaxed)) tail += pedals::repeatSeconds(delaySeconds(bpm_.load(std::memory_order_relaxed)), params_.get(idx_.delayFeedback) * 0.095);
    if (params_.getBool(idx_.reverbOn) || reverbRinging_.load(std::memory_order_relaxed)) tail += params_.get(idx_.reverbDecay);
    return std::min(tail, pedals::kMaxTailSeconds);
}

void NightrigDrumFx::prepare(double sampleRate, int maxBlockSize, int numChannels) {
    sr_ = sampleRate;
    maxBlock_ = std::max(1, maxBlockSize);
    channels_ = std::clamp(numChannels, 1, 2);
    for (auto* s : { &inGain_, &outGain_ }) s->prepare(sr_, 0.030);
    gate_.prepare(sr_); voice_.prepare(sr_); comp_.prepare(sr_); drive_.prepare(sr_); layer_.prepare(sr_);
    monoKey_.prepare(sr_); keyDelay_.prepare(drive_.latency() + 4);
    lofi_.prepare(sr_); chop_.prepare(sr_); mod_.prepare(sr_); delay_.prepare(sr_); reverbGate_.prepare(sr_); reverb_.prepare(sr_);
    output_.prepare(sr_, maxBlock_, channels_, drive_.latency());
    reset();
}

void NightrigDrumFx::reset() noexcept {
    inGain_.setImmediate(dbToGain(params_.get(idx_.inGain)));
    outGain_.setImmediate(dbToGain(params_.get(idx_.outGain)));
    gate_.reset(params_.getBool(idx_.gateOn));
    voice_.reset();
    comp_.reset(params_.getBool(idx_.compOn));
    drive_.reset(params_.getBool(idx_.driveOn), static_cast<QualityMode>(params_.getInt(idx_.quality)), driveSettings());
    monoKey_.reset(); keyDelay_.clear();
    layer_.reset(params_.getBool(idx_.layerOn));
    layerRinging_.store(0.0, std::memory_order_relaxed);
    lofi_.reset(params_.getBool(idx_.lofiOn));
    chop_.reset(params_.getBool(idx_.chopOn), params_.getInt(idx_.chopType));
    mod_.reset(params_.getBool(idx_.modOn), params_.getInt(idx_.modType));
    delay_.reset(params_.getBool(idx_.delayOn), delaySeconds(bpm_.load(std::memory_order_relaxed)));
    const auto& space = kSpaces[params_.getInt(idx_.reverbType)];
    reverbGate_.reset(space.gated);
    reverb_.reset(params_.getBool(idx_.reverbOn), static_cast<int>(space.type));
    output_.reset();
    output_.snapTo(params_.getBool(idx_.bypass), params_.getBool(idx_.delta));
    output_.setLatency(drive_.latency());
}

void NightrigDrumFx::process(ProcessContext& ctx) noexcept {
    ScopedNoDenormals noDenormals;
    const int nch = std::min(ctx.numChannels, channels_);
    if (nch <= 0 || ctx.numSamples <= 0 || maxBlock_ == 0) return;
    bpm_.store(pedals::beatAt(ctx, 0, sr_).bpm, std::memory_order_relaxed);
    for (int done = 0; done < ctx.numSamples;) {
        const int n = std::min(maxBlock_, ctx.numSamples - done);
        float* ch[2] = { ctx.channels[0] + done, nch > 1 ? ctx.channels[1] + done : nullptr };
        for (int c = 0; c < nch; ++c) sanitizeBuffer(ch[c], n);
        output_.captureDry(ch, nch, n);
        for (int start = 0; start < n; start += kChunk) {
            float* part[2] = { ch[0] + start, nch > 1 ? ch[1] + start : nullptr };
            // The host hears this chunk latencySamples() earlier than it is made.
            beat_ = pedals::beatAt(ctx, done + start - latencySamples(), sr_);
            processChunk(part, nch, std::min(kChunk, n - start));
        }
        output_.finish(ch, nch, n, params_.getBool(idx_.bypass), params_.getBool(idx_.delta), params_.getBool(idx_.match));
        done += n;
    }
}

void NightrigDrumFx::processChunk(float* const* ch, int nch, int n) noexcept {
    const auto p = [this](int i) { return static_cast<double>(params_.get(i)); };
    const auto on = [this](int i) { return params_.getBool(i); };
    std::array<std::array<double, kChunk>, 2> buffer;
    double* x[2] = { buffer[0].data(), buffer[1].data() };
    std::array<double, kChunk> key;
    std::array<float, kChunk> wetGain;

    inGain_.setTarget(dbToGain(params_.get(idx_.inGain)));
    outGain_.setTarget(dbToGain(params_.get(idx_.outGain)));
    float inPeak = 0.0f, outPeak = 0.0f;
    for (int i = 0; i < n; ++i) {
        const float g = inGain_.next();
        for (int c = 0; c < nch; ++c) { const float v = ch[c][i] * g; x[c][i] = v; inPeak = std::max(inPeak, std::fabs(v)); }
    }
    const int drum = params_.getInt(idx_.drum);
    gate_.process(x, nch, n, on(idx_.gateOn), drum, { p(idx_.gateThreshold), p(idx_.gateHold), p(idx_.gateRelease), p(idx_.gateRange) });
    // The layer and the reverb gate hear the cleaned drum before the other effects, late by the delay of the drive:
    // they act on the delayed track and must not get ahead of it.
    for (int i = 0; i < n; ++i) {
        keyDelay_.push(static_cast<float>(nch > 1 ? monoKey_.process(x[0][i], x[1][i]) : x[0][i]));
        key[static_cast<size_t>(i)] = keyDelay_.at(latencySamples());
    }
    voice_.process(x, nch, n, drum, { p(idx_.voice[0]), p(idx_.voice[1]), p(idx_.voice[2]), p(idx_.voice[3]), p(idx_.voice[4]), p(idx_.voice[5]) });
    comp_.process(x, nch, n, on(idx_.compOn), { p(idx_.compSquash), p(idx_.compAttack), p(idx_.compRelease), p(idx_.compMix) * 0.1, p(idx_.compLevel) });
    drive_.process(x, nch, n, on(idx_.driveOn), static_cast<QualityMode>(params_.getInt(idx_.quality)), driveSettings());
    for (int c = 0; c < nch; ++c) for (int i = 0; i < n; ++i) ch[c][i] = sanitize(static_cast<float>(x[c][i]));

    layer_.process(key.data(), ch, nch, n, on(idx_.layerOn), { params_.getInt(idx_.layerType), params_.getInt(idx_.layerFocus), p(idx_.layerSense), p(idx_.layerTune),
                                                              p(idx_.layerDecay), p(idx_.layerLevel), p(idx_.layerDirect) * p(idx_.layerDirect) * 0.01 });
    lofi_.process(ch, nch, n, on(idx_.lofiOn), p(idx_.lofiBits), p(idx_.lofiRate), p(idx_.lofiMix) * 0.1);
    chop_.process(ch, nch, n, on(idx_.chopOn), params_.getInt(idx_.chopType), kSliceBeats[params_.getInt(idx_.chopRate)], p(idx_.chopShape) * 0.1, p(idx_.chopMix) * 0.1, beat_);
    mod_.process(ch, nch, n, on(idx_.modOn), params_.getInt(idx_.modType), p(idx_.modRate), p(idx_.modDepth) * 0.1, p(idx_.modMix) * 0.1);
    delay_.process(ch, nch, n, on(idx_.delayOn), delaySeconds(beat_.bpm), p(idx_.delayFeedback) * 0.095, p(idx_.delayTone) * 0.1, p(idx_.delayMix) * 0.1, params_.getInt(idx_.delayMode) == 1);
    const auto& space = kSpaces[params_.getInt(idx_.reverbType)];
    reverbGate_.process(key.data(), wetGain.data(), n, space.gated, p(idx_.reverbHold));
    reverb_.process(ch, nch, n, on(idx_.reverbOn), static_cast<int>(space.type), p(idx_.reverbDecay), p(idx_.reverbTone) * 0.1, p(idx_.reverbMix) * 0.1, wetGain.data());
    delayRinging_.store(delay_.ringing(), std::memory_order_relaxed);
    reverbRinging_.store(reverb_.ringing(), std::memory_order_relaxed);
    reduction_.store(on(idx_.compOn) ? static_cast<float>(comp_.reductionDb()) : 0.0f, std::memory_order_relaxed);
    gateGain_.store(on(idx_.gateOn) ? static_cast<float>(gate_.gain()) : 1.0f, std::memory_order_relaxed);
    layerRinging_.store(layer_.ringSeconds(), std::memory_order_relaxed);
    hits_.store(layer_.hits(), std::memory_order_relaxed);

    for (int i = 0; i < n; ++i) {
        const float g = outGain_.next();
        for (int c = 0; c < nch; ++c) { ch[c][i] *= g; outPeak = std::max(outPeak, std::fabs(ch[c][i])); }
    }
    if (inPeak > inPeak_.load(std::memory_order_relaxed)) inPeak_.store(inPeak, std::memory_order_relaxed);
    if (outPeak > outPeak_.load(std::memory_order_relaxed)) outPeak_.store(outPeak, std::memory_order_relaxed);
}

} // namespace nightrig::drumfx

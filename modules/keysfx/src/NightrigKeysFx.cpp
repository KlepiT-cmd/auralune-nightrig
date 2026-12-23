#include "nightrig/keysfx/NightrigKeysFx.h"
#include <algorithm>
#include <cmath>

namespace nightrig::keysfx {

static constexpr const char* kVoiceIds[kNumVoiceKnobs] = { "voice.body", "voice.attack", "voice.tone", "voice.strings", "voice.width" };
static constexpr const char* kVoiceNames[kNumVoiceKnobs] = { "Body", "Attack", "Tone", "Strings", "Width" };
const char* NightrigKeysFx::voiceKnobId(int knob) noexcept { return kVoiceIds[knob]; }

static constexpr double kSliceBeats[] = { 2.0, 1.0, 0.5, 1.0 / 3.0, 0.25, 0.125 };

// IDs and numeric IDs are STABLE FOREVER (CLAUDE.md §6). New keyboards and types are appended.
// "def" is the neutral value; makeSpecs() then applies the first keyboard's starter settings.
static std::vector<ParamSpec> neutralSpecs() {
    std::vector<ParamSpec> s;
    std::vector<std::string> names, drives;
    for (const auto& k : keyboards()) names.emplace_back(k.name);
    for (const auto& d : keyDriveModels()) drives.emplace_back(d.name);
    const auto knob = [&s](const char* id, int num, const char* name, float def) { s.push_back(ParamSpec::floating(id, num, name, 0.0f, 10.0f, def)); };
    const auto on = [&s](const char* id, int num, const char* name) { s.push_back(ParamSpec::boolean(id, num, name, false)); };

    s.push_back(ParamSpec::choice("quality", 3, "Quality", { "Eco", "Normal", "Ultra" }, 1));
    on("bypass", 4, "Bypass"); on("delta", 5, "Delta Listen"); on("match", 6, "Loudness Match");
    s.push_back(ParamSpec::choice("keys.type", 10, "Keyboard", names, 0));
    for (int k = 0; k < kNumVoiceKnobs; ++k) knob(kVoiceIds[k], 20 + k, kVoiceNames[k], k == 3 ? 0.0f : 5.0f);
    s.push_back(ParamSpec::floating("in.gain", 50, "Input Trim", -24.0f, 24.0f, 0.0f, "dB"));
    s.push_back(ParamSpec::floating("out.gain", 70, "Output Gain", -24.0f, 24.0f, 0.0f, "dB"));
    on("comp.on", 100, "Compressor On"); knob("comp.sustain", 101, "Compressor Sustain", 3.0f); knob("comp.level", 102, "Compressor Level", 5.0f);
    on("wah.on", 110, "Wah On");
    s.push_back(ParamSpec::choice("wah.mode", 111, "Wah Mode", { "Touch", "Pedal" }, 0));
    knob("wah.position", 112, "Wah Position", 2.0f); knob("wah.sense", 113, "Wah Sensitivity", 5.0f);
    on("drive.on", 120, "Drive On");
    s.push_back(ParamSpec::choice("drive.type", 121, "Drive Type", drives, 0));
    knob("drive.gain", 122, "Drive Amount", 4.0f); knob("drive.tone", 123, "Drive Tone", 6.0f); knob("drive.level", 124, "Drive Level", 5.0f);
    on("mod.on", 130, "Modulation On");
    s.push_back(ParamSpec::choice("mod.type", 131, "Modulation Type", { "Chorus", "Flanger", "Phaser", "Tremolo", "Stereo Tremolo", "Scanner Vibrato" }, 0)); // order of pedals::ModType
    s.push_back(ParamSpec::floating("mod.rate", 132, "Modulation Rate", 0.05f, 12.0f, 0.8f, "Hz", true));
    knob("mod.depth", 133, "Modulation Depth", 5.0f); knob("mod.mix", 134, "Modulation Mix", 7.0f);
    s.push_back(ParamSpec::boolean("delay.on", 140, "Delay On", false));
    s.push_back(ParamSpec::floating("delay.time", 141, "Delay Time", 20.0f, 1500.0f, 380.0f, "ms", true));
    knob("delay.feedback", 142, "Delay Feedback", 3.5f); knob("delay.tone", 143, "Delay Tone", 5.0f); knob("delay.mix", 144, "Delay Mix", 2.0f);
    s.push_back(ParamSpec::choice("delay.mode", 145, "Delay Mode", { "Stereo", "Ping-Pong" }, 0));
    on("reverb.on", 150, "Reverb On");
    s.push_back(ParamSpec::choice("reverb.type", 151, "Reverb Type", { "Spring", "Room", "Plate", "Hall" }, 3));
    s.push_back(ParamSpec::floating("reverb.decay", 152, "Reverb Decay", 0.2f, 8.0f, 1.8f, "s", true));
    knob("reverb.tone", 153, "Reverb Tone", 5.0f); knob("reverb.mix", 154, "Reverb Mix", 2.0f);
    on("rotary.on", 160, "Rotary On");
    s.push_back(ParamSpec::choice("rotary.speed", 161, "Rotary Speed", { "Brake", "Slow", "Fast" }, 1));
    knob("rotary.balance", 162, "Rotary Drum/Horn", 5.0f); knob("rotary.accel", 163, "Rotary Acceleration", 5.0f);
    knob("rotary.distance", 164, "Rotary Mic Distance", 4.0f); knob("rotary.spread", 165, "Rotary Mic Spread", 7.0f);
    on("layer.on", 170, "Layer On");
    s.push_back(ParamSpec::choice("layer.type", 171, "Layer Sound", { "Strings", "High Strings", "Saw Synth", "Chip", "Dark Organ", "Bell" }, 0)); // order of pedals::LayerType
    knob("layer.swell", 172, "Layer Swell", 5.0f); knob("layer.release", 173, "Layer Release", 5.0f); knob("layer.tone", 174, "Layer Tone", 5.0f); knob("layer.level", 175, "Layer Level", 5.0f);
    knob("layer.direct", 176, "Layer Instrument", 10.0f); // what stays of the instrument itself while the layer is on
    on("lofi.on", 180, "Lo-Fi On");
    s.push_back(ParamSpec::floating("lofi.bits", 181, "Lo-Fi Bits", 2.0f, 16.0f, 8.0f, "bit"));
    s.push_back(ParamSpec::floating("lofi.rate", 182, "Lo-Fi Rate", 1000.0f, 48000.0f, 11025.0f, "Hz", true));
    knob("lofi.mix", 183, "Lo-Fi Mix", 10.0f);
    on("chop.on", 190, "Chop On");
    s.push_back(ParamSpec::choice("chop.type", 191, "Chop Type", { "Pulse", "Reverse", "Stutter", "Scratch" }, 0)); // order of pedals::ChopType
    s.push_back(ParamSpec::choice("chop.rate", 192, "Chop Slice", { "1/2", "1/4", "1/8", "1/8T", "1/16", "1/32" }, 2)); // kSliceBeats
    knob("chop.shape", 193, "Chop Shape", 7.0f); knob("chop.mix", 194, "Chop Mix", 10.0f);
    return s;
}

std::vector<std::pair<std::string, float>> NightrigKeysFx::starterSettings(int keyboard) {
    std::vector<std::pair<std::string, float>> out;
    const auto& starter = keyboards()[static_cast<size_t>(keyboard)].starter;
    for (const auto& s : neutralSpecs()) {
        if (s.numericId < 10 || s.id == "in.gain" || s.id == "out.gain") continue;
        float v = s.id == "keys.type" ? static_cast<float>(keyboard) : s.def;
        for (const auto& [id, value] : starter) if (s.id == id) v = value;
        out.emplace_back(s.id, v);
    }
    return out;
}

std::vector<ParamSpec> NightrigKeysFx::makeSpecs() {
    auto specs = neutralSpecs();
    for (const auto& [id, v] : starterSettings(0))
        for (auto& s : specs) if (s.id == id) s.def = v;
    return specs;
}

NightrigKeysFx::NightrigKeysFx() : params_(makeSpecs()),
    drive_{ pedals::DrivePedal(keyDriveModels().data(), kNumKeyDrives), pedals::DrivePedal(keyDriveModels().data(), kNumKeyDrives) } {
    auto at = [this](const char* id) { return params_.indexOf(id); };
    idx_.keyboard = at("keys.type"); idx_.inGain = at("in.gain"); idx_.outGain = at("out.gain");
    idx_.quality = at("quality"); idx_.bypass = at("bypass"); idx_.delta = at("delta"); idx_.match = at("match");
    for (int k = 0; k < kNumVoiceKnobs; ++k) idx_.voice[static_cast<size_t>(k)] = at(kVoiceIds[k]);
    idx_.compOn = at("comp.on"); idx_.compSustain = at("comp.sustain"); idx_.compLevel = at("comp.level");
    idx_.wahOn = at("wah.on"); idx_.wahMode = at("wah.mode"); idx_.wahPosition = at("wah.position"); idx_.wahSense = at("wah.sense");
    idx_.driveOn = at("drive.on"); idx_.driveType = at("drive.type"); idx_.driveGain = at("drive.gain"); idx_.driveTone = at("drive.tone"); idx_.driveLevel = at("drive.level");
    idx_.modOn = at("mod.on"); idx_.modType = at("mod.type"); idx_.modRate = at("mod.rate"); idx_.modDepth = at("mod.depth"); idx_.modMix = at("mod.mix");
    idx_.rotaryOn = at("rotary.on"); idx_.rotarySpeed = at("rotary.speed"); idx_.rotaryBalance = at("rotary.balance"); idx_.rotaryAccel = at("rotary.accel");
    idx_.rotaryDistance = at("rotary.distance"); idx_.rotarySpread = at("rotary.spread");
    idx_.delayOn = at("delay.on"); idx_.delayTime = at("delay.time"); idx_.delayFeedback = at("delay.feedback"); idx_.delayTone = at("delay.tone");
    idx_.delayMix = at("delay.mix"); idx_.delayMode = at("delay.mode");
    idx_.reverbOn = at("reverb.on"); idx_.reverbType = at("reverb.type"); idx_.reverbDecay = at("reverb.decay"); idx_.reverbTone = at("reverb.tone"); idx_.reverbMix = at("reverb.mix");
    idx_.layerOn = at("layer.on"); idx_.layerType = at("layer.type"); idx_.layerSwell = at("layer.swell"); idx_.layerRelease = at("layer.release");
    idx_.layerTone = at("layer.tone"); idx_.layerLevel = at("layer.level"); idx_.layerDirect = at("layer.direct");
    idx_.lofiOn = at("lofi.on"); idx_.lofiBits = at("lofi.bits"); idx_.lofiRate = at("lofi.rate"); idx_.lofiMix = at("lofi.mix");
    idx_.chopOn = at("chop.on"); idx_.chopType = at("chop.type"); idx_.chopRate = at("chop.rate"); idx_.chopShape = at("chop.shape"); idx_.chopMix = at("chop.mix");
}

double NightrigKeysFx::tailSeconds() const noexcept {
    double tail = 0.05;
    const auto& k = keyboards()[static_cast<size_t>(params_.getInt(idx_.keyboard))];
    if (k.stringGain > 0.0 && params_.get(idx_.voice[3]) > 0.0f) tail += k.stringSeconds;
    if (params_.getBool(idx_.layerOn)) tail += pedals::NoteLayer::kHoldSeconds + pedals::NoteLayer::releaseSeconds(params_.get(idx_.layerRelease) * 0.1);
    if (params_.getBool(idx_.chopOn)) // the slice before, at the slowest tempo
        tail += 2.0 * kSliceBeats[params_.getInt(idx_.chopRate)] * 60.0 / pedals::Chopper::kMinBpm;
    if (params_.getBool(idx_.delayOn) || delayRinging_.load(std::memory_order_relaxed)) { // repeats down to -60 dB
        const double loss = -20.0 * std::log10(std::clamp(params_.get(idx_.delayFeedback) * 0.095, 1e-3, 0.95));
        tail += params_.get(idx_.delayTime) * 0.001 * (1.0 + 60.0 / loss);
    }
    if (params_.getBool(idx_.reverbOn) || reverbRinging_.load(std::memory_order_relaxed)) tail += params_.get(idx_.reverbDecay);
    return tail;
}

void NightrigKeysFx::prepare(double sampleRate, int maxBlockSize, int numChannels) {
    sr_ = sampleRate;
    maxBlock_ = std::max(1, maxBlockSize);
    channels_ = std::clamp(numChannels, 1, 2);
    latency_ = 0;
    for (auto q : { QualityMode::Eco, QualityMode::Normal, QualityMode::Ultra })
        latency_ = std::max(latency_, Oversampler::latencyForFactor(oversamplingFactor(q, sr_)));
    for (auto* s : { &inGain_, &outGain_ }) s->prepare(sr_, 0.030);
    driveMix_.prepare(sr_, 0.015);
    voice_.prepare(sr_);
    for (auto& c : comp_) c.prepare(sr_);
    for (auto& w : wah_) w.prepare(sr_);
    for (auto& o : over_) o.prepare(kChunk);
    for (auto* set : { &direct_, &align_ }) for (auto& l : *set) l.prepare(latency_ + 4);
    layer_.prepare(sr_); lofi_.prepare(sr_); chop_.prepare(sr_);
    mod_.prepare(sr_); rotary_.prepare(sr_); delay_.prepare(sr_); reverb_.prepare(sr_);
    output_.prepare(sr_, maxBlock_, channels_, latency_);
    reset();
}

void NightrigKeysFx::startDrive() noexcept {
    factor_ = oversamplingFactor(static_cast<QualityMode>(params_.getInt(idx_.quality)), sr_);
    for (auto& o : over_) o.setFactor(factor_);
    for (auto& d : drive_) { d.setSampleRate(sr_ * factor_); d.reset(true, params_.getInt(idx_.driveType)); }
    for (auto& l : align_) l.clear();
    driveWarmUp_ = latency_ + static_cast<int>(0.005 * sr_);
    driveRunning_ = true;
}

void NightrigKeysFx::reset() noexcept {
    inGain_.setImmediate(dbToGain(params_.get(idx_.inGain)));
    outGain_.setImmediate(dbToGain(params_.get(idx_.outGain)));
    voice_.reset();
    for (auto& c : comp_) c.reset(params_.getBool(idx_.compOn));
    for (auto& w : wah_) w.reset(params_.getBool(idx_.wahOn));
    for (auto& l : direct_) l.clear();
    startDrive();
    driveRunning_ = params_.getBool(idx_.driveOn);
    driveWarmUp_ = 0;
    driveMix_.setImmediate(driveRunning_ ? 1.0f : 0.0f);
    layer_.reset(params_.getBool(idx_.layerOn), params_.getInt(idx_.layerType));
    lofi_.reset(params_.getBool(idx_.lofiOn));
    chop_.reset(params_.getBool(idx_.chopOn), params_.getInt(idx_.chopType));
    mod_.reset(params_.getBool(idx_.modOn), params_.getInt(idx_.modType));
    rotary_.reset(params_.getBool(idx_.rotaryOn), static_cast<pedals::RotarySpeed>(params_.getInt(idx_.rotarySpeed)));
    delay_.reset(params_.getBool(idx_.delayOn), params_.get(idx_.delayTime) * 0.001);
    reverb_.reset(params_.getBool(idx_.reverbOn), params_.getInt(idx_.reverbType));
    output_.reset();
    output_.snapTo(params_.getBool(idx_.bypass), params_.getBool(idx_.delta));
    output_.setLatency(latency_);
}

// A quality change fades to the direct sound, rebuilds the oversampler and fades back in.
void NightrigKeysFx::processDrive(double* const* x, int nch, int n) noexcept {
    const bool on = params_.getBool(idx_.driveOn);
    const bool current = factor_ == oversamplingFactor(static_cast<QualityMode>(params_.getInt(idx_.quality)), sr_);
    if (!driveMix_.isSmoothing() && driveMix_.current() <= 0.0f) {
        if (!on) driveRunning_ = false;
        else if (!driveRunning_ || !current) startDrive();
    }
    driveWarmUp_ = std::max(0, driveWarmUp_ - n);
    driveMix_.setTarget(on && current && driveWarmUp_ == 0 ? 1.0f : 0.0f);

    constexpr double kVolts = 1.5; // full scale at the input of the circuit
    std::array<std::array<double, kChunk>, 2> wet{};
    if (driveRunning_) {
        const int extra = latency_ - over_[0].latencySamples();
        for (int c = 0; c < nch; ++c) {
            const auto k = static_cast<size_t>(c);
            double* v = over_[k].upsample(x[c], n);
            const int m = n * factor_;
            for (int i = 0; i < m; ++i) v[i] *= kVolts;
            drive_[k].process(v, m, true, params_.getInt(idx_.driveType), params_.get(idx_.driveGain), params_.get(idx_.driveTone), params_.get(idx_.driveLevel));
            for (int i = 0; i < m; ++i) v[i] /= kVolts;
            over_[k].downsample(wet[k].data(), n);
            for (int i = 0; i < n; ++i) { align_[k].push(static_cast<float>(wet[k][static_cast<size_t>(i)])); wet[k][static_cast<size_t>(i)] = align_[k].at(extra); }
        }
    }
    for (int i = 0; i < n; ++i) {
        const double t = driveMix_.next(), mix = t * t * (3.0 - 2.0 * t);
        for (int c = 0; c < nch; ++c) {
            const auto k = static_cast<size_t>(c);
            direct_[k].push(static_cast<float>(x[c][i]));
            const double dry = direct_[k].at(latency_);
            x[c][i] = dry + mix * (wet[k][static_cast<size_t>(i)] - dry);
        }
    }
}

void NightrigKeysFx::process(ProcessContext& ctx) noexcept {
    ScopedNoDenormals noDenormals;
    const int nch = std::min(ctx.numChannels, channels_);
    if (nch <= 0 || ctx.numSamples <= 0 || maxBlock_ == 0) return;
    for (int done = 0; done < ctx.numSamples;) {
        const int n = std::min(maxBlock_, ctx.numSamples - done);
        float* ch[2] = { ctx.channels[0] + done, nch > 1 ? ctx.channels[1] + done : nullptr };
        for (int c = 0; c < nch; ++c) sanitizeBuffer(ch[c], n);
        output_.captureDry(ch, nch, n);
        for (int start = 0; start < n; start += kChunk) {
            float* part[2] = { ch[0] + start, nch > 1 ? ch[1] + start : nullptr };
            // The host hears this chunk latency_ samples earlier than it is made.
            beat_ = { ctx.bpm, ctx.beat + (done + start - latency_) * ctx.bpm / (60.0 * sr_), ctx.playing && ctx.bpm > 0.0 };
            processChunk(part, nch, std::min(kChunk, n - start));
        }
        output_.finish(ch, nch, n, params_.getBool(idx_.bypass), params_.getBool(idx_.delta), params_.getBool(idx_.match));
        done += n;
    }
}

void NightrigKeysFx::processChunk(float* const* ch, int nch, int n) noexcept {
    const auto p = [this](int i) { return static_cast<double>(params_.get(i)); };
    const auto on = [this](int i) { return params_.getBool(i); };
    std::array<std::array<double, kChunk>, 2> buffer;
    double* x[2] = { buffer[0].data(), buffer[1].data() };
    std::array<double, kChunk> key;

    inGain_.setTarget(dbToGain(params_.get(idx_.inGain)));
    outGain_.setTarget(dbToGain(params_.get(idx_.outGain)));
    float inPeak = 0.0f, outPeak = 0.0f;
    for (int i = 0; i < n; ++i) {
        const float g = inGain_.next();
        for (int c = 0; c < nch; ++c) { const float v = ch[c][i] * g; x[c][i] = v; inPeak = std::max(inPeak, std::fabs(v)); }
    }
    voice_.process(x, nch, n, params_.getInt(idx_.keyboard), { p(idx_.voice[0]), p(idx_.voice[1]), p(idx_.voice[2]), p(idx_.voice[3]), p(idx_.voice[4]) });

    std::array<double, kChunk> notes; // the layer hears the instrument itself, not the effects
    for (int i = 0; i < n; ++i) notes[static_cast<size_t>(i)] = nch > 1 ? 0.5 * (x[0][i] + x[1][i]) : x[0][i];

    // Both sides follow the louder one, so the stereo picture stays put.
    const auto listen = [&] { for (int i = 0; i < n; ++i) key[static_cast<size_t>(i)] = nch > 1 ? std::max(std::fabs(x[0][i]), std::fabs(x[1][i])) : x[0][i]; };
    listen();
    for (int c = 0; c < nch; ++c) comp_[static_cast<size_t>(c)].process(x[c], n, on(idx_.compOn), p(idx_.compSustain), p(idx_.compLevel), key.data());
    listen();
    for (int c = 0; c < nch; ++c) wah_[static_cast<size_t>(c)].process(x[c], n, on(idx_.wahOn), params_.getInt(idx_.wahMode) == 1, p(idx_.wahPosition), p(idx_.wahSense), key.data());
    processDrive(x, nch, n);
    for (int c = 0; c < nch; ++c) for (int i = 0; i < n; ++i) ch[c][i] = sanitize(static_cast<float>(x[c][i]));

    layer_.process(notes.data(), ch, nch, n, on(idx_.layerOn), params_.getInt(idx_.layerType), p(idx_.layerSwell) * 0.1, p(idx_.layerRelease) * 0.1,
                   p(idx_.layerTone) * 0.1, p(idx_.layerLevel) * 0.1, p(idx_.layerDirect) * p(idx_.layerDirect) * 0.01);
    lofi_.process(ch, nch, n, on(idx_.lofiOn), p(idx_.lofiBits), p(idx_.lofiRate), p(idx_.lofiMix) * 0.1);
    chop_.process(ch, nch, n, on(idx_.chopOn), params_.getInt(idx_.chopType), kSliceBeats[params_.getInt(idx_.chopRate)], p(idx_.chopShape) * 0.1, p(idx_.chopMix) * 0.1, beat_);
    mod_.process(ch, nch, n, on(idx_.modOn), params_.getInt(idx_.modType), p(idx_.modRate), p(idx_.modDepth) * 0.1, p(idx_.modMix) * 0.1);
    rotary_.process(ch, nch, n, on(idx_.rotaryOn), { static_cast<pedals::RotarySpeed>(params_.getInt(idx_.rotarySpeed)), p(idx_.rotaryBalance) * 0.1,
                                                     p(idx_.rotaryAccel) * 0.1, p(idx_.rotaryDistance) * 0.1, p(idx_.rotarySpread) * 0.1 });
    delay_.process(ch, nch, n, on(idx_.delayOn), p(idx_.delayTime) * 0.001, p(idx_.delayFeedback) * 0.095, p(idx_.delayTone) * 0.1,
                   p(idx_.delayMix) * 0.1, params_.getInt(idx_.delayMode) == 1);
    reverb_.process(ch, nch, n, on(idx_.reverbOn), params_.getInt(idx_.reverbType), p(idx_.reverbDecay), p(idx_.reverbTone) * 0.1, p(idx_.reverbMix) * 0.1);
    delayRinging_.store(delay_.ringing(), std::memory_order_relaxed);
    reverbRinging_.store(reverb_.ringing(), std::memory_order_relaxed);
    hornAngle_.store(static_cast<float>(rotary_.hornAngle()), std::memory_order_relaxed);
    drumAngle_.store(static_cast<float>(rotary_.drumAngle()), std::memory_order_relaxed);

    for (int i = 0; i < n; ++i) {
        const float g = outGain_.next();
        for (int c = 0; c < nch; ++c) { ch[c][i] *= g; outPeak = std::max(outPeak, std::fabs(ch[c][i])); }
    }
    if (inPeak > inPeak_.load(std::memory_order_relaxed)) inPeak_.store(inPeak, std::memory_order_relaxed);
    if (outPeak > outPeak_.load(std::memory_order_relaxed)) outPeak_.store(outPeak, std::memory_order_relaxed);
}

} // namespace nightrig::keysfx

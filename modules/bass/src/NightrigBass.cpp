#include "nightrig/bass/NightrigBass.h"
#include <algorithm>
#include <cmath>

namespace nightrig::bass {

using amp::kNumKnobs;

// The slots of amp::Knob under names that fit a bass panel; each head labels the ones it uses.
static constexpr const char* kKnobIds[kNumKnobs] = { "amp.gain", "amp.gain2", "amp.bass", "amp.mid", "amp.treble", "amp.himid", "amp.depth", "amp.master", "amp.freq" };
static constexpr const char* kKnobNames[kNumKnobs] = { "Gain", "Gain 2 / Blend", "Bass", "Low Mid", "Treble", "High Mid / Presence", "Depth", "Master", "Mid Frequency" };
const char* NightrigBass::knobId(int knob) noexcept { return kKnobIds[knob]; }

static constexpr double kSliceBeats[] = { 2.0, 1.0, 0.5, 1.0 / 3.0, 0.25, 0.125 };
static constexpr double kEchoBeats[] = { 0.0, 1.0, 0.75, 0.5, 1.0 / 3.0, 0.25 }; // 0 = use the Time knob
static constexpr double kFallbackBpm = 120.0;                                    // no host tempo: as the chop does
static constexpr double kDirectGain = 1.46;                                      // DI as loud as the amplifiers
static constexpr int kDefaultHead = 2;

// IDs and numeric IDs are STABLE FOREVER (CLAUDE.md §6). New heads, cabinets and types are appended.
std::vector<ParamSpec> NightrigBass::makeSpecs() {
    std::vector<ParamSpec> s;
    std::vector<std::string> heads, drives, cabs = { "Matched to Head", "User IR" };
    for (const auto& h : headModels()) heads.emplace_back(h.archetype);
    for (const auto& c : cabinets()) cabs.emplace_back(c.name);
    for (const auto& d : driveModels()) drives.emplace_back(d.name);
    const auto knob = [&s](const char* id, int num, const char* name, float def) { s.push_back(ParamSpec::floating(id, num, name, 0.0f, 10.0f, def)); };
    const auto on = [&s](const char* id, int num, const char* name, bool def = false) { s.push_back(ParamSpec::boolean(id, num, name, def)); };
    const auto range = [&s](const char* id, int num, const char* name, float lo, float hi, float def, const char* unit, bool log) { s.push_back(ParamSpec::floating(id, num, name, lo, hi, def, unit, log)); };
    const auto pick = [&s](const char* id, int num, const char* name, std::vector<std::string> c, int def) { s.push_back(ParamSpec::choice(id, num, name, std::move(c), def)); };

    pick("quality", 3, "Quality", { "Eco", "Normal", "Ultra" }, 1);
    on("bypass", 4, "Bypass"); on("delta", 5, "Delta Listen"); on("match", 6, "Loudness Match");
    pick("amp.head", 10, "Amp Head", heads, kDefaultHead);
    pick("amp.mode", 11, "Amp Channel", { "A", "B", "C" }, 0);
    for (int i = 0; i < kNumKnobs; ++i) knob(kKnobIds[i], 20 + i, kKnobNames[i], headModels()[kDefaultHead].defaults[static_cast<size_t>(i)]);
    on("amp.bright", 40, "Bright Switch");
    knob("amp.sag", 41, "Sag", 5.0f); knob("amp.bias", 42, "Bias", 5.0f);
    on("amp.deep", 43, "Deep / Contour Switch");
    range("in.gain", 50, "Input Trim", -24.0f, 24.0f, 0.0f, "dB", false);
    pick("in.source", 51, "Input Source", { "Input 1 (Left)", "Input 2 (Right)", "Sum 1+2" }, 0);
    range("gate.threshold", 52, "Gate Threshold", -90.0f, -20.0f, -90.0f, "dB", false);
    on("cab.on", 60, "Cabinet On", true); pick("cab.type", 61, "Cabinet", cabs, 0);
    pick("cab.mic", 62, "Microphone", { "Dynamic", "Ribbon", "Condenser", "Large Dynamic" }, 3);
    knob("cab.position", 63, "Mic Position", 3.0f); knob("cab.distance", 64, "Mic Distance", 2.0f); knob("cab.room", 65, "Room", 1.0f);
    range("out.gain", 70, "Output Gain", -24.0f, 24.0f, 0.0f, "dB", false);
    knob("di.mix", 71, "DI Blend", 0.0f);                                             // 0 = amplifier only, 10 = DI only
    range("space.lows", 72, "Dry Lows", 0.0f, 300.0f, 120.0f, "Hz", false);           // below this the space effects stay out
    on("comp.on", 100, "Compressor On"); knob("comp.sustain", 101, "Compressor Sustain", 4.0f); knob("comp.level", 102, "Compressor Level", 5.0f);
    on("oct.on", 110, "Octaver On"); knob("oct.sub", 111, "Octave Down", 6.0f); knob("oct.up", 112, "Octave Up", 0.0f);
    knob("oct.dry", 113, "Octaver Dry", 10.0f); knob("oct.tone", 114, "Octaver Tone", 3.0f);
    on("filter.on", 120, "Envelope Filter On"); pick("filter.type", 121, "Envelope Filter Type", { "Low-Pass Up", "Band-Pass Up", "Low-Pass Down" }, 0); // pedals::FilterFxType
    knob("filter.sense", 122, "Envelope Filter Sensitivity", 6.0f); range("filter.freq", 123, "Envelope Filter Frequency", 60.0f, 2000.0f, 150.0f, "Hz", true);
    knob("filter.reso", 124, "Envelope Filter Resonance", 6.0f); knob("filter.mix", 125, "Envelope Filter Mix", 10.0f);
    on("synth.on", 130, "Synth On"); pick("synth.type", 131, "Synth Wave", { "Saw", "Square", "Sub Saw", "Fat" }, 0);          // pedals::SynthType
    range("synth.cutoff", 132, "Synth Cutoff", 60.0f, 4000.0f, 250.0f, "Hz", true); knob("synth.sense", 133, "Synth Sensitivity", 5.0f);
    knob("synth.reso", 134, "Synth Resonance", 5.0f); knob("synth.mix", 135, "Synth Mix", 10.0f);
    on("drive.on", 140, "Drive On"); pick("drive.type", 141, "Drive Pedal", drives, 1);
    knob("drive.gain", 142, "Drive Amount", 5.0f); knob("drive.tone", 143, "Drive Tone", 5.0f); knob("drive.level", 144, "Drive Level", 5.0f);
    knob("drive.blend", 145, "Drive Blend", 10.0f); range("drive.lows", 146, "Drive Clean Lows", 0.0f, 400.0f, 100.0f, "Hz", false);
    on("chop.on", 150, "Chop On"); pick("chop.type", 151, "Chop Type", { "Pulse", "Reverse", "Stutter", "Scratch" }, 0);       // pedals::ChopType
    pick("chop.rate", 152, "Chop Slice", { "1/2", "1/4", "1/8", "1/8T", "1/16", "1/32" }, 2);                                  // kSliceBeats
    knob("chop.shape", 153, "Chop Shape", 5.0f); knob("chop.mix", 154, "Chop Mix", 10.0f);
    on("mod.on", 160, "Modulation On");
    pick("mod.type", 161, "Modulation Type", { "Chorus", "Flanger", "Phaser", "Tremolo", "Stereo Tremolo", "Scanner Vibrato" }, 0); // pedals::ModType
    range("mod.rate", 162, "Modulation Rate", 0.05f, 12.0f, 0.6f, "Hz", true); knob("mod.depth", 163, "Modulation Depth", 5.0f); knob("mod.mix", 164, "Modulation Mix", 6.0f);
    on("delay.on", 170, "Delay On"); range("delay.time", 171, "Delay Time", 20.0f, 1500.0f, 380.0f, "ms", true);
    pick("delay.sync", 172, "Delay Sync", { "Free", "1/4", "1/8 dotted", "1/8", "1/8T", "1/16" }, 0);                          // kEchoBeats
    knob("delay.feedback", 173, "Delay Feedback", 3.0f); knob("delay.tone", 174, "Delay Tone", 5.0f); knob("delay.mix", 175, "Delay Mix", 2.0f);
    pick("delay.mode", 176, "Delay Mode", { "Stereo", "Ping-Pong" }, 0);
    on("reverb.on", 180, "Reverb On"); pick("reverb.type", 181, "Reverb Type", { "Spring", "Room", "Plate", "Hall" }, 1);      // pedals::ReverbType
    range("reverb.decay", 182, "Reverb Decay", 0.2f, 8.0f, 1.0f, "s", true); knob("reverb.tone", 183, "Reverb Tone", 5.0f); knob("reverb.mix", 184, "Reverb Mix", 2.0f);
    return s;
}

NightrigBass::NightrigBass() : params_(makeSpecs()), engine_(headModels().data(), kNumHeads, driveModels().data(), kNumDrives) {
    auto at = [this](const char* id) { return params_.indexOf(id); };
    idx_.head = at("amp.head"); idx_.mode = at("amp.mode"); idx_.bright = at("amp.bright"); idx_.deep = at("amp.deep"); idx_.sag = at("amp.sag"); idx_.bias = at("amp.bias");
    idx_.inGain = at("in.gain"); idx_.inSource = at("in.source"); idx_.gate = at("gate.threshold");
    idx_.cabOn = at("cab.on"); idx_.cab = at("cab.type"); idx_.mic = at("cab.mic"); idx_.micPos = at("cab.position"); idx_.micDist = at("cab.distance"); idx_.room = at("cab.room");
    idx_.outGain = at("out.gain"); idx_.diMix = at("di.mix"); idx_.spaceLows = at("space.lows");
    idx_.quality = at("quality"); idx_.bypass = at("bypass"); idx_.delta = at("delta"); idx_.match = at("match");
    for (int i = 0; i < kNumKnobs; ++i) idx_.knobs[static_cast<size_t>(i)] = at(kKnobIds[i]);
    idx_.compOn = at("comp.on"); idx_.compSustain = at("comp.sustain"); idx_.compLevel = at("comp.level");
    idx_.octOn = at("oct.on"); idx_.octSub = at("oct.sub"); idx_.octUp = at("oct.up"); idx_.octDry = at("oct.dry"); idx_.octTone = at("oct.tone");
    idx_.filterOn = at("filter.on"); idx_.filterType = at("filter.type"); idx_.filterSense = at("filter.sense"); idx_.filterFreq = at("filter.freq");
    idx_.filterReso = at("filter.reso"); idx_.filterMix = at("filter.mix");
    idx_.synthOn = at("synth.on"); idx_.synthType = at("synth.type"); idx_.synthCutoff = at("synth.cutoff"); idx_.synthSense = at("synth.sense");
    idx_.synthReso = at("synth.reso"); idx_.synthMix = at("synth.mix");
    idx_.driveOn = at("drive.on"); idx_.driveType = at("drive.type"); idx_.driveGain = at("drive.gain"); idx_.driveTone = at("drive.tone"); idx_.driveLevel = at("drive.level");
    idx_.driveBlend = at("drive.blend"); idx_.driveLows = at("drive.lows");
    idx_.chopOn = at("chop.on"); idx_.chopType = at("chop.type"); idx_.chopRate = at("chop.rate"); idx_.chopShape = at("chop.shape"); idx_.chopMix = at("chop.mix");
    idx_.modOn = at("mod.on"); idx_.modType = at("mod.type"); idx_.modRate = at("mod.rate"); idx_.modDepth = at("mod.depth"); idx_.modMix = at("mod.mix");
    idx_.delayOn = at("delay.on"); idx_.delayTime = at("delay.time"); idx_.delaySync = at("delay.sync"); idx_.delayFeedback = at("delay.feedback");
    idx_.delayTone = at("delay.tone"); idx_.delayMix = at("delay.mix"); idx_.delayMode = at("delay.mode");
    idx_.reverbOn = at("reverb.on"); idx_.reverbType = at("reverb.type"); idx_.reverbDecay = at("reverb.decay"); idx_.reverbTone = at("reverb.tone"); idx_.reverbMix = at("reverb.mix");
}

double NightrigBass::delaySeconds(double bpm) const noexcept {
    const double beats = kEchoBeats[params_.getInt(idx_.delaySync)];
    if (beats <= 0.0) return params_.get(idx_.delayTime) * 0.001;
    double t = beats * 60.0 / (bpm > 0.001 ? bpm : kFallbackBpm);
    while (t > pedals::Delay::kMaxSeconds) t *= 0.5; // very slow songs: stay on the grid
    return t;
}

double NightrigBass::tailSeconds() const noexcept {
    double tail = 0.15; // the cabinet
    if (params_.getBool(idx_.chopOn)) tail += 2.0 * kSliceBeats[params_.getInt(idx_.chopRate)] * 60.0 / pedals::Chopper::kMinBpm;
    if (params_.getBool(idx_.delayOn) || delayRinging_.load(std::memory_order_relaxed)) tail += pedals::repeatSeconds(delaySeconds(bpm_.load(std::memory_order_relaxed)), params_.get(idx_.delayFeedback) * 0.095);
    if (params_.getBool(idx_.reverbOn) || reverbRinging_.load(std::memory_order_relaxed)) tail += params_.get(idx_.reverbDecay);
    return std::min(tail, pedals::kMaxTailSeconds);
}

amp::DriveSettings NightrigBass::driveSettings() const noexcept {
    return { params_.getBool(idx_.driveOn), params_.getInt(idx_.driveType), params_.get(idx_.driveGain), params_.get(idx_.driveTone), params_.get(idx_.driveLevel),
             params_.get(idx_.driveBlend) * 0.1, params_.get(idx_.driveLows) < 20.0f ? 0.0 : params_.get(idx_.driveLows) };
}

int NightrigBass::resolvedCab() const noexcept {
    const int c = params_.getInt(idx_.cab);
    return c <= kCabUser ? headModels()[static_cast<size_t>(params_.getInt(idx_.head))].cabinet : c - 2;
}

bool NightrigBass::updateNonRealtime() {
    const int cab = resolvedCab();
    const auto p = [this](int i) { return static_cast<double>(params_.get(i)); };
    return cab_.update(cab, cabinets()[static_cast<size_t>(cab)], params_.getInt(idx_.cab) == kCabUser,
                       { params_.getInt(idx_.mic), p(idx_.micPos) * 0.1, p(idx_.micDist) * 0.1, p(idx_.room) * 0.1 });
}

void NightrigBass::prepare(double sampleRate, int maxBlockSize, int numChannels) {
    sr_ = sampleRate;
    maxBlock_ = std::max(1, maxBlockSize);
    channels_ = std::clamp(numChannels, 1, 2);
    factor_ = oversamplingFactor(static_cast<QualityMode>(params_.getInt(idx_.quality)), sr_);
    engine_.prepare(sr_, kChunk, factor_);
    for (auto& s : knobs_) s.prepare(sr_, 0.030);
    for (auto* s : { &inGain_, &outGain_, &sag_, &bias_, &bright_, &deep_, &diMix_ }) s->prepare(sr_, 0.030);
    cabMix_.prepare(sr_, 0.015);
    switchFade_.prepare(sr_, 0.010);
    output_.prepare(sr_, maxBlock_, channels_, 64);
    comp_.prepare(sr_); follower_.prepare(sr_); octaver_.prepare(sr_); filter_.prepare(sr_); synth_.prepare(sr_);
    di_.prepare(64);
    chop_.prepare(sr_); modLows_.prepare(sr_); spaceLows_.prepare(sr_); mod_.prepare(sr_); delay_.prepare(sr_); reverb_.prepare(sr_);
    const auto n = static_cast<size_t>(maxBlock_);
    mono_.assign(n, 0.0f); direct_.assign(n, 0.0f);
    for (auto& w : wet_) w.assign(n, 0.0f);
    gate_.prepare(sr_);
    cab_.prepare(sr_, channels_);
    updateNonRealtime();
    cab_.consume();
    reset();
}

void NightrigBass::reset() noexcept {
    for (size_t i = 0; i < knobs_.size(); ++i) knobs_[i].setImmediate(params_.get(idx_.knobs[i]));
    inGain_.setImmediate(dbToGain(params_.get(idx_.inGain)));
    outGain_.setImmediate(dbToGain(params_.get(idx_.outGain)));
    sag_.setImmediate(params_.get(idx_.sag) * 0.1f);
    bias_.setImmediate(params_.get(idx_.bias) * 0.1f);
    bright_.setImmediate(params_.getBool(idx_.bright) ? 1.0f : 0.0f);
    deep_.setImmediate(params_.getBool(idx_.deep) ? 1.0f : 0.0f);
    diMix_.setImmediate(params_.get(idx_.diMix) * 0.1f);
    cabMix_.setImmediate(params_.getBool(idx_.cabOn) ? 1.0f : 0.0f);
    switchFade_.setImmediate(1.0f);
    source_ = params_.getInt(idx_.inSource);
    warmUp_ = 0;
    factor_ = oversamplingFactor(static_cast<QualityMode>(params_.getInt(idx_.quality)), sr_);
    engine_.setOversampling(factor_);
    engine_.select(params_.getInt(idx_.head), params_.getInt(idx_.mode));
    engine_.resetDrive(driveSettings());
    comp_.reset(params_.getBool(idx_.compOn));
    follower_.reset();
    octaver_.reset(params_.getBool(idx_.octOn));
    filter_.reset(params_.getBool(idx_.filterOn), params_.getInt(idx_.filterType));
    synth_.reset(params_.getBool(idx_.synthOn), params_.getInt(idx_.synthType));
    di_.clear();
    chop_.reset(params_.getBool(idx_.chopOn), params_.getInt(idx_.chopType));
    modLows_.reset(); spaceLows_.reset();
    mod_.reset(params_.getBool(idx_.modOn), params_.getInt(idx_.modType));
    delay_.reset(params_.getBool(idx_.delayOn), delaySeconds(bpm_.load(std::memory_order_relaxed)));
    reverb_.reset(params_.getBool(idx_.reverbOn), params_.getInt(idx_.reverbType));
    cab_.reset();
    gate_.reset();
    output_.reset();
    output_.snapTo(params_.getBool(idx_.bypass), params_.getBool(idx_.delta));
    output_.setLatency(engine_.latencySamples());
    latency_.store(engine_.latencySamples(), std::memory_order_release);
}

// Head, channel, quality and input changes: fade out, switch while silent, let the filters settle, fade in.
void NightrigBass::updateSelection() noexcept {
    const int head = params_.getInt(idx_.head);
    const int mode = std::min(params_.getInt(idx_.mode), headModels()[static_cast<size_t>(head)].numModes() - 1);
    const int factor = oversamplingFactor(static_cast<QualityMode>(params_.getInt(idx_.quality)), sr_);
    const int source = params_.getInt(idx_.inSource);
    if (head == engine_.head() && mode == engine_.mode() && factor == factor_ && source == source_) {
        if (warmUp_ <= 0) switchFade_.setTarget(1.0f);
        return;
    }
    switchFade_.setTarget(0.0f);
    if (switchFade_.isSmoothing()) return;
    if (factor != factor_) {
        factor_ = factor;
        engine_.setOversampling(factor);
        output_.setLatency(engine_.latencySamples());
        latency_.store(engine_.latencySamples(), std::memory_order_release);
    }
    source_ = source;
    engine_.select(head, mode);
    warmUp_ = engine_.latencySamples() + static_cast<int>(0.010 * sr_);
}

void NightrigBass::process(ProcessContext& ctx) noexcept {
    ScopedNoDenormals noDenormals;
    const int nch = std::min(ctx.numChannels, channels_);
    if (nch <= 0 || ctx.numSamples <= 0 || maxBlock_ == 0) return;
    bpm_.store(pedals::beatAt(ctx, 0, sr_).bpm, std::memory_order_relaxed);
    for (int done = 0; done < ctx.numSamples;) {
        const int n = std::min(maxBlock_, ctx.numSamples - done);
        float* ch[2] = { ctx.channels[0] + done, nch > 1 ? ctx.channels[1] + done : nullptr };
        // The host hears this block latencySamples() earlier than it is made.
        beat_ = pedals::beatAt(ctx, done - latencySamples(), sr_);
        processChunk(ch, nch, n);
        done += n;
    }
}

/** Pedals in front of the amplifier; in_ holds the gated bass. */
void NightrigBass::processFront(int n) noexcept {
    const auto p = [this](int i) { return static_cast<double>(params_.get(i)); };
    const auto on = [this](int i) { return params_.getBool(i); };
    key_ = in_; // the followers hear the bass itself, before any effect
    if (on(idx_.octOn) || on(idx_.synthOn)) {
        for (int i = 0; i < n; ++i) {
            const auto k = static_cast<size_t>(i);
            follower_.push(key_[k]);
            phase_[k] = follower_.phase(); level_[k] = follower_.level(); increment_[k] = follower_.increment();
        }
        // The fade-out below goes on from here, also after a block shorter than the arrays.
        for (auto k = static_cast<size_t>(n); k < phase_.size(); ++k) { phase_[k] = follower_.phase(); level_[k] = follower_.level(); increment_[k] = follower_.increment(); }
        note_.store(follower_.level() > 1e-3 ? static_cast<float>(follower_.frequency()) : 0.0f, std::memory_order_relaxed);
    } else {
        for (int i = 0; i < n; ++i) { // fading out: keep the phase running
            const auto k = static_cast<size_t>(i);
            phase_[k] = std::fmod((i > 0 ? phase_[k - 1] : phase_.back()) + increment_[k], 2.0);
            level_[k] = level_.back() * 0.999;
        }
        level_.fill(level_[static_cast<size_t>(n - 1)]);
        phase_.back() = phase_[static_cast<size_t>(n - 1)];
        note_.store(0.0f, std::memory_order_relaxed);
    }
    comp_.process(in_.data(), n, on(idx_.compOn), p(idx_.compSustain), p(idx_.compLevel));
    octaver_.process(in_.data(), phase_.data(), level_.data(), n, on(idx_.octOn), p(idx_.octSub), p(idx_.octUp), p(idx_.octDry), p(idx_.octTone));
    synth_.process(in_.data(), key_.data(), phase_.data(), level_.data(), increment_.data(), n, on(idx_.synthOn), params_.getInt(idx_.synthType),
                   p(idx_.synthCutoff), p(idx_.synthSense), p(idx_.synthReso), p(idx_.synthMix));
    filter_.process(in_.data(), key_.data(), n, on(idx_.filterOn), params_.getInt(idx_.filterType), p(idx_.filterFreq), p(idx_.filterSense), p(idx_.filterReso), p(idx_.filterMix));
}

void NightrigBass::processSpace(float* const* ch, int nch, int n) noexcept {
    const auto p = [this](int i) { return static_cast<double>(params_.get(i)); };
    const auto on = [this](int i) { return params_.getBool(i); };
    chop_.process(ch, nch, n, on(idx_.chopOn), params_.getInt(idx_.chopType), kSliceBeats[params_.getInt(idx_.chopRate)], p(idx_.chopShape) * 0.1, p(idx_.chopMix) * 0.1, beat_);
    const double lows = p(idx_.spaceLows) < 20.0 ? 0.0 : p(idx_.spaceLows);
    const auto type = static_cast<pedals::ModType>(params_.getInt(idx_.modType));
    const bool tremolo = type == pedals::ModType::Tremolo || type == pedals::ModType::StereoTremolo; // moves the whole sound
    modLows_.split(ch, nch, n, on(idx_.modOn) && !tremolo ? lows : 0.0);
    mod_.process(ch, nch, n, on(idx_.modOn), static_cast<int>(type), p(idx_.modRate), p(idx_.modDepth) * 0.1, p(idx_.modMix) * 0.1);
    modLows_.join(ch, nch, n);
    spaceLows_.split(ch, nch, n, on(idx_.delayOn) || on(idx_.reverbOn) ? lows : 0.0);
    delay_.process(ch, nch, n, on(idx_.delayOn), delaySeconds(beat_.bpm), p(idx_.delayFeedback) * 0.095, p(idx_.delayTone) * 0.1, p(idx_.delayMix) * 0.1, params_.getInt(idx_.delayMode) == 1);
    reverb_.process(ch, nch, n, on(idx_.reverbOn), params_.getInt(idx_.reverbType), p(idx_.reverbDecay), p(idx_.reverbTone) * 0.1, p(idx_.reverbMix) * 0.1);
    spaceLows_.join(ch, nch, n);
    delayRinging_.store(delay_.ringing(), std::memory_order_relaxed);
    reverbRinging_.store(reverb_.ringing(), std::memory_order_relaxed);
}

void NightrigBass::processChunk(float* const* ch, int nch, int n) noexcept {
    for (int c = 0; c < nch; ++c) sanitizeBuffer(ch[c], n);
    output_.captureDry(ch, nch, n);
    cab_.consume();
    inGain_.setTarget(dbToGain(params_.get(idx_.inGain)));
    outGain_.setTarget(dbToGain(params_.get(idx_.outGain)));
    sag_.setTarget(params_.get(idx_.sag) * 0.1f);
    bias_.setTarget(params_.get(idx_.bias) * 0.1f);
    bright_.setTarget(params_.getBool(idx_.bright) ? 1.0f : 0.0f);
    deep_.setTarget(params_.getBool(idx_.deep) ? 1.0f : 0.0f);
    cabMix_.setTarget(params_.getBool(idx_.cabOn) ? 1.0f : 0.0f);
    diMix_.setTarget(params_.get(idx_.diMix) * 0.1f);
    for (size_t i = 0; i < knobs_.size(); ++i) knobs_[i].setTarget(params_.get(idx_.knobs[i]));

    float inPeak = 0.0f, outPeak = 0.0f;
    for (int start = 0, len = 0; start < n; start += len) {
        updateSelection();
        // A step ends with the fade or the warm-up, so that a switch sounds the same at any block size.
        len = std::min(kChunk, n - start);
        if (switchFade_.isSmoothing()) len = std::min(len, switchFade_.remaining());
        if (warmUp_ > 0) { len = std::min(len, warmUp_); warmUp_ -= len; }
        const double trim = dbToGain(headModels()[static_cast<size_t>(engine_.head())].modes[static_cast<size_t>(engine_.mode())].trimDb);
        for (int i = 0; i < len; ++i) {
            const float l = ch[0][start + i], r = nch > 1 ? ch[1][start + i] : l;
            const float x = (source_ == 0 ? l : source_ == 1 ? r : 0.5f * (l + r)) * inGain_.next();
            inPeak = std::max(inPeak, std::fabs(x));
            in_[static_cast<size_t>(i)] = x * gate_.gain(x, params_.get(idx_.gate), 0.050); // a low B lasts 32 ms
        }
        processFront(len);
        amp::Panel panel;
        for (size_t k = 0; k < knobs_.size(); ++k) panel.knobs[k] = knobs_[k].skip(len);
        panel.bright = bright_.skip(len);
        panel.deep = deep_.skip(len);
        panel.sag = sag_.skip(len);
        panel.bias = bias_.skip(len);
        engine_.process(in_.data(), driven_.data(), len, panel, driveSettings());
        const int late = engine_.latencySamples();
        for (int i = 0; i < len; ++i) {
            const auto k = static_cast<size_t>(start + i);
            const float f = switchFade_.next(), fade = f * f * (3.0f - 2.0f * f);
            mono_[k] = sanitize(static_cast<float>(driven_[static_cast<size_t>(i)] * trim)) * fade;
            di_.push(sanitize(static_cast<float>(in_[static_cast<size_t>(i)] * kDirectGain)));
            direct_[k] = di_.at(late) * fade;
        }
    }

    for (int c = 0; c < nch; ++c) cab_.process(c, mono_.data(), wet_[static_cast<size_t>(c)].data(), n);
    for (int i = 0; i < n; ++i) {
        const auto k = static_cast<size_t>(i);
        const float m = cabMix_.next(), b = diMix_.next(), head = mono_[k];
        for (int c = 0; c < nch; ++c) {
            const float speaker = head + m * (wet_[static_cast<size_t>(c)][k] - head);
            ch[c][i] = speaker + b * (direct_[k] - speaker);
        }
    }
    for (int start = 0; start < n; start += kChunk) {
        float* part[2] = { ch[0] + start, nch > 1 ? ch[1] + start : nullptr };
        const int len = std::min(kChunk, n - start);
        processSpace(part, nch, len);
        beat_.position += len * beat_.bpm / (60.0 * sr_);
    }
    for (int i = 0; i < n; ++i) {
        const float g = outGain_.next();
        for (int c = 0; c < nch; ++c) { ch[c][i] *= g; outPeak = std::max(outPeak, std::fabs(ch[c][i])); }
    }
    if (inPeak > inPeak_.load(std::memory_order_relaxed)) inPeak_.store(inPeak, std::memory_order_relaxed);
    if (outPeak > outPeak_.load(std::memory_order_relaxed)) outPeak_.store(outPeak, std::memory_order_relaxed);
    output_.finish(ch, nch, n, params_.getBool(idx_.bypass), params_.getBool(idx_.delta), params_.getBool(idx_.match));
}

} // namespace nightrig::bass

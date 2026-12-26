#include "nightrig/acousticfx/NightrigAcousticFx.h"
#include <algorithm>
#include <cmath>

namespace nightrig::acousticfx {

static constexpr const char* kVoiceIds[kNumVoiceKnobs] = { "voice.warmth", "voice.presence", "voice.air", "voice.attack", "voice.tame", "voice.width" };
const char* NightrigAcousticFx::voiceKnobId(int knob) noexcept { return kVoiceIds[knob]; }

static constexpr double kEchoBeats[] = { 0.0, 1.0, 0.75, 0.5, 1.0 / 3.0, 0.25 }; // 0 = use the Time knob
static constexpr double kFallbackBpm = 120.0; // no host tempo

// IDs and numeric IDs are STABLE FOREVER (CLAUDE.md §6). New instruments and types are appended.
// "def" is the neutral value; makeSpecs() then applies the first instrument's starter settings.
static std::vector<ParamSpec> neutralSpecs() {
    std::vector<ParamSpec> s;
    std::vector<std::string> names, drives, bodies, mutes;
    for (const auto& d : instruments()) names.emplace_back(d.name);
    for (const auto& d : acousticDriveModels()) drives.emplace_back(d.name);
    for (int t = 0; t < kNumBodies; ++t) bodies.emplace_back(bodyName(t));
    for (int t = 0; t < kNumMutes; ++t) mutes.emplace_back(muteName(t));
    const auto knob = [&s](const char* id, int num, const char* name, float def) { s.push_back(ParamSpec::floating(id, num, name, 0.0f, 10.0f, def)); };
    const auto on = [&s](const char* id, int num, const char* name) { s.push_back(ParamSpec::boolean(id, num, name, false)); };
    const auto range = [&s](const char* id, int num, const char* name, float lo, float hi, float def, const char* unit, bool log) { s.push_back(ParamSpec::floating(id, num, name, lo, hi, def, unit, log)); };
    const auto pick = [&s](const char* id, int num, const char* name, std::vector<std::string> c, int def) { s.push_back(ParamSpec::choice(id, num, name, std::move(c), def)); };

    pick("quality", 3, "Quality", { "Eco", "Normal", "Ultra" }, 1);
    on("bypass", 4, "Bypass"); on("delta", 5, "Delta Listen"); on("match", 6, "Loudness Match");
    pick("instrument.type", 10, "Instrument", names, 0);
    knob("voice.warmth", 20, "Warmth", 5.0f); knob("voice.presence", 21, "Presence", 5.0f); knob("voice.air", 22, "Air", 5.0f);
    knob("voice.attack", 23, "Attack", 5.0f); knob("voice.tame", 24, "Tame Noise", 0.0f); knob("voice.width", 25, "Width", 5.0f);
    range("in.gain", 50, "Input Trim", -24.0f, 24.0f, 0.0f, "dB", false);
    range("out.gain", 70, "Output Gain", -24.0f, 24.0f, 0.0f, "dB", false);
    on("comp.on", 100, "Compressor On"); knob("comp.sustain", 101, "Compressor Sustain", 3.0f); knob("comp.level", 102, "Compressor Level", 5.0f); knob("comp.mix", 103, "Compressor Mix", 10.0f);
    on("swell.on", 110, "Swell On"); range("swell.time", 111, "Swell Time", 20.0f, 2000.0f, 250.0f, "ms", true); knob("swell.mix", 112, "Swell Mix", 10.0f);
    on("body.on", 120, "Body On"); pick("body.type", 121, "Body Type", bodies, 0);
    knob("body.size", 122, "Body Size", 5.0f); knob("body.ring", 123, "Body Ring", 5.0f); knob("body.mix", 124, "Body Mix", 5.0f);
    on("mute.on", 130, "Mute On"); pick("mute.type", 131, "Mute Type", mutes, 0);
    knob("mute.close", 132, "Mute Close", 8.0f); knob("mute.motion", 133, "Mute Motion", 0.0f); knob("mute.level", 134, "Mute Level", 5.0f);
    on("drive.on", 140, "Drive On"); pick("drive.type", 141, "Drive Type", drives, 0);
    knob("drive.gain", 142, "Drive Amount", 4.0f); knob("drive.tone", 143, "Drive Tone", 8.0f); knob("drive.level", 144, "Drive Level", 5.0f); knob("drive.mix", 145, "Drive Mix", 10.0f);
    on("harmony.on", 150, "Harmony On");
    pick("harmony.type", 151, "Harmony Type", { "Octave Down", "Octave Up", "Two Octaves", "Twelve String", "Fifth", "Fifth & Octave" }, 1); // order of HarmonyType
    knob("harmony.detune", 152, "Harmony Detune", 3.0f); knob("harmony.tone", 153, "Harmony Tone", 7.0f); knob("harmony.level", 154, "Harmony Level", 5.0f);
    knob("harmony.direct", 155, "Harmony Direct Sound", 10.0f);
    on("strings.on", 160, "Resonant Strings On");
    pick("strings.type", 161, "Resonant Strings Tuning", { "Drone", "Open Fifths", "Major", "Minor", "Chromatic" }, 1); // order of StringTuning
    pick("strings.key", 162, "Resonant Strings Key", { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0);
    range("strings.decay", 163, "Resonant Strings Decay", 0.2f, 12.0f, 2.5f, "s", true); knob("strings.tone", 164, "Resonant Strings Tone", 6.0f); knob("strings.level", 165, "Resonant Strings Level", 4.0f);
    on("ensemble.on", 170, "Ensemble On"); pick("ensemble.type", 171, "Ensemble Type", { "Section", "Double", "Musette" }, 0); // order of EnsembleType
    pick("ensemble.players", 172, "Ensemble Players", { "2", "3", "4", "5", "6", "7", "8" }, 4);
    knob("ensemble.detune", 173, "Ensemble Detune", 4.0f); knob("ensemble.width", 174, "Ensemble Width", 8.0f); knob("ensemble.mix", 175, "Ensemble Mix", 5.0f);
    on("mod.on", 180, "Modulation On");
    pick("mod.type", 181, "Modulation Type", { "Chorus", "Flanger", "Phaser", "Tremolo", "Stereo Tremolo", "Scanner Vibrato" }, 0); // order of pedals::ModType
    range("mod.rate", 182, "Modulation Rate", 0.05f, 12.0f, 0.8f, "Hz", true); knob("mod.depth", 183, "Modulation Depth", 5.0f); knob("mod.mix", 184, "Modulation Mix", 5.0f);
    on("delay.on", 190, "Delay On"); range("delay.time", 191, "Delay Time", 20.0f, 1500.0f, 380.0f, "ms", true);
    pick("delay.sync", 192, "Delay Sync", { "Free", "1/4", "1/8 dotted", "1/8", "1/8T", "1/16" }, 0); // kEchoBeats
    knob("delay.feedback", 193, "Delay Feedback", 3.0f); knob("delay.tone", 194, "Delay Tone", 5.0f); knob("delay.mix", 195, "Delay Mix", 2.0f);
    pick("delay.mode", 196, "Delay Mode", { "Stereo", "Ping-Pong" }, 0);
    on("reverb.on", 200, "Reverb On"); pick("reverb.type", 201, "Reverb Type", { "Spring", "Room", "Plate", "Hall" }, 3); // order of pedals::ReverbType
    range("reverb.decay", 202, "Reverb Decay", 0.2f, 12.0f, 2.0f, "s", true); knob("reverb.tone", 203, "Reverb Tone", 5.0f); knob("reverb.mix", 204, "Reverb Mix", 2.0f);
    return s;
}

std::vector<std::pair<std::string, float>> NightrigAcousticFx::starterSettings(int instrument) {
    std::vector<std::pair<std::string, float>> out;
    const auto& starter = instruments()[static_cast<size_t>(instrument)].starter;
    for (const auto& s : neutralSpecs()) {
        if (s.numericId < 10 || s.id == "in.gain" || s.id == "out.gain") continue;
        float v = s.id == "instrument.type" ? static_cast<float>(instrument) : s.def;
        for (const auto& [id, value] : starter) if (s.id == id) v = value;
        out.emplace_back(s.id, v);
    }
    return out;
}

std::vector<ParamSpec> NightrigAcousticFx::makeSpecs() {
    auto specs = neutralSpecs();
    for (const auto& [id, v] : starterSettings(0))
        for (auto& s : specs) if (s.id == id) s.def = v;
    return specs;
}

NightrigAcousticFx::NightrigAcousticFx() : params_(makeSpecs()), drive_(acousticDriveModels().data(), kNumAcousticDrives) {
    auto at = [this](const char* id) { return params_.indexOf(id); };
    idx_.instrument = at("instrument.type"); idx_.inGain = at("in.gain"); idx_.outGain = at("out.gain");
    idx_.quality = at("quality"); idx_.bypass = at("bypass"); idx_.delta = at("delta"); idx_.match = at("match");
    for (int k = 0; k < kNumVoiceKnobs; ++k) idx_.voice[static_cast<size_t>(k)] = at(kVoiceIds[k]);
    idx_.compOn = at("comp.on"); idx_.compSustain = at("comp.sustain"); idx_.compLevel = at("comp.level"); idx_.compMix = at("comp.mix"); idx_.swellOn = at("swell.on"); idx_.swellTime = at("swell.time");
    idx_.swellMix = at("swell.mix"); idx_.bodyOn = at("body.on"); idx_.bodyType = at("body.type"); idx_.bodySize = at("body.size"); idx_.bodyRing = at("body.ring");
    idx_.bodyMix = at("body.mix"); idx_.muteOn = at("mute.on"); idx_.muteType = at("mute.type"); idx_.muteClose = at("mute.close"); idx_.muteMotion = at("mute.motion");
    idx_.muteLevel = at("mute.level"); idx_.driveOn = at("drive.on"); idx_.driveType = at("drive.type"); idx_.driveGain = at("drive.gain"); idx_.driveTone = at("drive.tone");
    idx_.driveLevel = at("drive.level"); idx_.driveMix = at("drive.mix"); idx_.harmonyOn = at("harmony.on"); idx_.harmonyType = at("harmony.type"); idx_.harmonyDetune = at("harmony.detune");
    idx_.harmonyTone = at("harmony.tone"); idx_.harmonyLevel = at("harmony.level"); idx_.harmonyDirect = at("harmony.direct"); idx_.stringsOn = at("strings.on"); idx_.stringsType = at("strings.type");
    idx_.stringsKey = at("strings.key"); idx_.stringsDecay = at("strings.decay"); idx_.stringsTone = at("strings.tone"); idx_.stringsLevel = at("strings.level"); idx_.ensembleOn = at("ensemble.on");
    idx_.ensembleType = at("ensemble.type"); idx_.ensemblePlayers = at("ensemble.players"); idx_.ensembleDetune = at("ensemble.detune"); idx_.ensembleWidth = at("ensemble.width"); idx_.ensembleMix = at("ensemble.mix");
    idx_.modOn = at("mod.on"); idx_.modType = at("mod.type"); idx_.modRate = at("mod.rate"); idx_.modDepth = at("mod.depth"); idx_.modMix = at("mod.mix");
    idx_.delayOn = at("delay.on"); idx_.delayTime = at("delay.time"); idx_.delaySync = at("delay.sync"); idx_.delayFeedback = at("delay.feedback"); idx_.delayTone = at("delay.tone");
    idx_.delayMix = at("delay.mix"); idx_.delayMode = at("delay.mode"); idx_.reverbOn = at("reverb.on"); idx_.reverbType = at("reverb.type"); idx_.reverbDecay = at("reverb.decay");
    idx_.reverbTone = at("reverb.tone"); idx_.reverbMix = at("reverb.mix");
}

double NightrigAcousticFx::delaySeconds(double bpm) const noexcept {
    const double beats = kEchoBeats[params_.getInt(idx_.delaySync)];
    if (beats <= 0.0) return params_.get(idx_.delayTime) * 0.001;
    double t = beats * 60.0 / (bpm > 0.0 ? bpm : kFallbackBpm);
    while (t > pedals::Delay::kMaxSeconds) t *= 0.5; // very slow songs: stay on the grid
    return t;
}

pedals::DriveSection::Settings NightrigAcousticFx::driveSettings() const noexcept {
    return { params_.getInt(idx_.driveType), params_.get(idx_.driveGain), params_.get(idx_.driveTone), params_.get(idx_.driveLevel), params_.get(idx_.driveMix) * 0.1 };
}

double NightrigAcousticFx::tailSeconds() const noexcept {
    double tail = 0.05;
    if (params_.getBool(idx_.bodyOn)) tail += 0.35 * std::exp2((params_.get(idx_.bodyRing) - 5.0) / 2.5 + (params_.get(idx_.bodySize) - 5.0) / 5.0); // the lowest resonance rings longest
    if (params_.getBool(idx_.driveOn)) tail += 0.08; // its low filters at full gain
    if (params_.getBool(idx_.harmonyOn)) tail += 0.07;
    if (params_.getBool(idx_.ensembleOn)) tail += 0.07;
    if (params_.getBool(idx_.stringsOn)) tail += params_.get(idx_.stringsDecay);
    if (params_.getBool(idx_.delayOn) || delayRinging_.load(std::memory_order_relaxed)) tail += pedals::repeatSeconds(delaySeconds(bpm_.load(std::memory_order_relaxed)), params_.get(idx_.delayFeedback) * 0.095);
    if (params_.getBool(idx_.reverbOn) || reverbRinging_.load(std::memory_order_relaxed)) tail += params_.get(idx_.reverbDecay);
    return std::min(tail, pedals::kMaxTailSeconds);
}

void NightrigAcousticFx::prepare(double sampleRate, int maxBlockSize, int numChannels) {
    sr_ = sampleRate;
    maxBlock_ = std::max(1, maxBlockSize);
    channels_ = std::clamp(numChannels, 1, 2);
    for (auto* s : { &inGain_, &outGain_, &compMix_ }) s->prepare(sr_, 0.030);
    for (auto& c : comp_) c.prepare(sr_);
    voice_.prepare(sr_); swell_.prepare(sr_); body_.prepare(sr_); mute_.prepare(sr_); drive_.prepare(sr_);
    harmony_.prepare(sr_); strings_.prepare(sr_); ensemble_.prepare(sr_); mod_.prepare(sr_); delay_.prepare(sr_); reverb_.prepare(sr_);
    output_.prepare(sr_, maxBlock_, channels_, drive_.latency());
    reset();
}

void NightrigAcousticFx::reset() noexcept {
    const auto on = [this](int i) { return params_.getBool(i); };
    const auto type = [this](int i) { return params_.getInt(i); };
    inGain_.setImmediate(dbToGain(params_.get(idx_.inGain)));
    outGain_.setImmediate(dbToGain(params_.get(idx_.outGain)));
    compMix_.setImmediate(params_.get(idx_.compMix) * 0.1f);
    voice_.reset();
    for (auto& c : comp_) c.reset(on(idx_.compOn));
    swell_.reset(on(idx_.swellOn));
    body_.reset(on(idx_.bodyOn), type(idx_.bodyType));
    mute_.reset(on(idx_.muteOn), type(idx_.muteType));
    drive_.reset(on(idx_.driveOn), static_cast<QualityMode>(type(idx_.quality)), driveSettings());
    harmony_.reset(on(idx_.harmonyOn), type(idx_.harmonyType));
    strings_.reset(on(idx_.stringsOn), type(idx_.stringsType), type(idx_.stringsKey));
    ensemble_.reset(on(idx_.ensembleOn), type(idx_.ensembleType));
    mod_.reset(on(idx_.modOn), type(idx_.modType));
    delay_.reset(on(idx_.delayOn), delaySeconds(bpm_.load(std::memory_order_relaxed)));
    reverb_.reset(on(idx_.reverbOn), type(idx_.reverbType));
    output_.reset();
    output_.snapTo(on(idx_.bypass), on(idx_.delta));
    output_.setLatency(drive_.latency());
}

void NightrigAcousticFx::process(ProcessContext& ctx) noexcept {
    ScopedNoDenormals noDenormals;
    const int nch = std::min(ctx.numChannels, channels_);
    if (nch <= 0 || ctx.numSamples <= 0 || maxBlock_ == 0) return;
    const double bpm = pedals::beatAt(ctx, 0, sr_).bpm; // 0 = unknown, also for a bad value from the host
    bpm_.store(bpm, std::memory_order_relaxed);
    for (int done = 0; done < ctx.numSamples;) {
        const int n = std::min(maxBlock_, ctx.numSamples - done);
        float* ch[2] = { ctx.channels[0] + done, nch > 1 ? ctx.channels[1] + done : nullptr };
        for (int c = 0; c < nch; ++c) sanitizeBuffer(ch[c], n);
        output_.captureDry(ch, nch, n);
        for (int start = 0; start < n; start += kChunk) {
            float* part[2] = { ch[0] + start, nch > 1 ? ch[1] + start : nullptr };
            processChunk(part, nch, std::min(kChunk, n - start), bpm);
        }
        output_.finish(ch, nch, n, params_.getBool(idx_.bypass), params_.getBool(idx_.delta), params_.getBool(idx_.match));
        done += n;
    }
}

void NightrigAcousticFx::processChunk(float* const* ch, int nch, int n, double bpm) noexcept {
    const auto p = [this](int i) { return static_cast<double>(params_.get(i)); };
    const auto on = [this](int i) { return params_.getBool(i); };
    const auto type = [this](int i) { return params_.getInt(i); };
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
    voice_.process(x, nch, n, type(idx_.instrument), { p(idx_.voice[0]), p(idx_.voice[1]), p(idx_.voice[2]), p(idx_.voice[3]), p(idx_.voice[4]), p(idx_.voice[5]) });
    for (int i = 0; i < n; ++i) key[static_cast<size_t>(i)] = nch > 1 ? std::max(std::fabs(x[0][i]), std::fabs(x[1][i])) : x[0][i]; // one gain for both sides
    const auto played = buffer; // Mix blends the untouched playing back in
    for (int c = 0; c < nch; ++c) comp_[static_cast<size_t>(c)].process(x[c], n, on(idx_.compOn), p(idx_.compSustain), p(idx_.compLevel), key.data());
    compMix_.setTarget(params_.get(idx_.compMix) * 0.1f);
    for (int i = 0; i < n; ++i) {
        const double dry = 1.0 - static_cast<double>(compMix_.next());
        if (dry > 0.0) for (int c = 0; c < nch; ++c) x[c][i] += dry * (played[static_cast<size_t>(c)][static_cast<size_t>(i)] - x[c][i]);
    }
    swell_.process(x, nch, n, on(idx_.swellOn), p(idx_.swellTime), p(idx_.swellMix) * 0.1);
    body_.process(x, nch, n, on(idx_.bodyOn), type(idx_.bodyType), p(idx_.bodySize), p(idx_.bodyRing), p(idx_.bodyMix) * 0.1);
    mute_.process(x, nch, n, on(idx_.muteOn), type(idx_.muteType), p(idx_.muteClose) * 0.1, p(idx_.muteMotion) * 0.1, p(idx_.muteLevel));
    drive_.process(x, nch, n, on(idx_.driveOn), static_cast<QualityMode>(type(idx_.quality)), driveSettings());
    for (int c = 0; c < nch; ++c) for (int i = 0; i < n; ++i) ch[c][i] = sanitize(static_cast<float>(x[c][i]));

    harmony_.process(ch, nch, n, on(idx_.harmonyOn), type(idx_.harmonyType), { p(idx_.harmonyDetune) * 0.1, p(idx_.harmonyTone) * 0.1, p(idx_.harmonyLevel) * 0.1, p(idx_.harmonyDirect) * 0.1 });
    strings_.process(ch, nch, n, on(idx_.stringsOn), type(idx_.stringsType), type(idx_.stringsKey), p(idx_.stringsDecay), p(idx_.stringsTone) * 0.1, p(idx_.stringsLevel) * 0.1);
    ensemble_.process(ch, nch, n, on(idx_.ensembleOn), type(idx_.ensembleType), { 2.0 + type(idx_.ensemblePlayers), p(idx_.ensembleDetune) * 0.1, p(idx_.ensembleWidth) * 0.1, p(idx_.ensembleMix) * 0.1 });
    mod_.process(ch, nch, n, on(idx_.modOn), type(idx_.modType), p(idx_.modRate), p(idx_.modDepth) * 0.1, p(idx_.modMix) * 0.1);
    delay_.process(ch, nch, n, on(idx_.delayOn), delaySeconds(bpm), p(idx_.delayFeedback) * 0.095, p(idx_.delayTone) * 0.1, p(idx_.delayMix) * 0.1, type(idx_.delayMode) == 1);
    reverb_.process(ch, nch, n, on(idx_.reverbOn), type(idx_.reverbType), p(idx_.reverbDecay), p(idx_.reverbTone) * 0.1, p(idx_.reverbMix) * 0.1);
    delayRinging_.store(delay_.ringing(), std::memory_order_relaxed);
    reverbRinging_.store(reverb_.ringing(), std::memory_order_relaxed);
    tamed_.store(static_cast<float>(voice_.tamedDb()), std::memory_order_relaxed);
    muted_.store(on(idx_.muteOn) ? static_cast<float>(mute_.closed()) : 0.0f, std::memory_order_relaxed);

    for (int i = 0; i < n; ++i) {
        const float g = outGain_.next();
        for (int c = 0; c < nch; ++c) { ch[c][i] *= g; outPeak = std::max(outPeak, std::fabs(ch[c][i])); }
    }
    if (inPeak > inPeak_.load(std::memory_order_relaxed)) inPeak_.store(inPeak, std::memory_order_relaxed);
    if (outPeak > outPeak_.load(std::memory_order_relaxed)) outPeak_.store(outPeak, std::memory_order_relaxed);
}

} // namespace nightrig::acousticfx

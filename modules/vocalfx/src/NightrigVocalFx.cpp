#include "nightrig/vocalfx/NightrigVocalFx.h"
#include <algorithm>
#include <cmath>

namespace nightrig::vocalfx {

static constexpr const char* kVoiceIds[kNumVoiceKnobs] = { "voice.chest", "voice.nose", "voice.presence", "voice.air", "voice.width" };
const char* NightrigVocalFx::voiceKnobId(int knob) noexcept { return kVoiceIds[knob]; }

static constexpr double kSliceBeats[] = { 2.0, 1.0, 0.5, 1.0 / 3.0, 0.25, 0.125 };
static constexpr double kEchoBeats[] = { 0.0, 1.0, 0.75, 0.5, 1.0 / 3.0, 0.25 }; // 0 = use the Time knob
static constexpr double kFallbackBpm = 120.0; // no host tempo: as the chop does

// IDs and numeric IDs are STABLE FOREVER (CLAUDE.md §6). New voices and types are appended.
// "def" is the neutral value; makeSpecs() then applies the first voice's starter settings.
static std::vector<ParamSpec> neutralSpecs() {
    std::vector<ParamSpec> s;
    std::vector<std::string> names, drives;
    for (const auto& v : voices()) names.emplace_back(v.name);
    for (const auto& d : vocalDriveModels()) drives.emplace_back(d.name);
    const auto knob = [&s](const char* id, int num, const char* name, float def) { s.push_back(ParamSpec::floating(id, num, name, 0.0f, 10.0f, def)); };
    const auto on = [&s](const char* id, int num, const char* name) { s.push_back(ParamSpec::boolean(id, num, name, false)); };
    const auto range = [&s](const char* id, int num, const char* name, float lo, float hi, float def, const char* unit, bool log) { s.push_back(ParamSpec::floating(id, num, name, lo, hi, def, unit, log)); };
    const auto pick = [&s](const char* id, int num, const char* name, std::vector<std::string> c, int def) { s.push_back(ParamSpec::choice(id, num, name, std::move(c), def)); };

    pick("quality", 3, "Quality", { "Eco", "Normal", "Ultra" }, 1);
    on("bypass", 4, "Bypass"); on("delta", 5, "Delta Listen"); on("match", 6, "Loudness Match");
    pick("voice.type", 10, "Voice", names, 0);
    pick("song.key", 11, "Key", { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0);
    pick("song.scale", 12, "Scale", { "Chromatic", "Major", "Minor", "Harm. Minor" }, 0); // order of Scale
    knob("voice.chest", 20, "Chest", 5.0f); knob("voice.nose", 21, "Nose", 5.0f); knob("voice.presence", 22, "Presence", 5.0f);
    knob("voice.air", 23, "Air", 5.0f); knob("voice.width", 24, "Width", 5.0f);
    range("in.gain", 50, "Input Trim", -24.0f, 24.0f, 0.0f, "dB", false);
    range("out.gain", 70, "Output Gain", -24.0f, 24.0f, 0.0f, "dB", false);
    on("clean.on", 100, "Clean-Up On"); range("clean.lowcut", 101, "Low Cut", 20.0f, 400.0f, 80.0f, "Hz", true);
    knob("clean.deess", 102, "De-Ess", 5.0f); knob("clean.depop", 103, "De-Pop", 5.0f); knob("clean.breath", 104, "Breath Control", 0.0f);
    range("clean.gate", 105, "Gate Threshold", -80.0f, -20.0f, -80.0f, "dB", false); // lowest = off
    on("tune.on", 110, "Tune On"); knob("tune.amount", 111, "Tune Amount", 8.0f); knob("tune.speed", 112, "Tune Speed", 6.0f);
    range("tune.shift", 113, "Tune Shift", -12.0f, 12.0f, 0.0f, "st", false); range("tune.formant", 114, "Tune Formant", -12.0f, 12.0f, 0.0f, "st", false);
    on("comp.on", 120, "Compressor On"); knob("comp.squash", 121, "Compressor Squash", 4.0f); knob("comp.speed", 122, "Compressor Speed", 5.0f);
    knob("comp.mix", 123, "Compressor Mix", 10.0f); knob("comp.level", 124, "Compressor Level", 5.0f);
    on("drive.on", 130, "Drive On"); pick("drive.type", 131, "Drive Type", drives, 0);
    knob("drive.gain", 132, "Drive Amount", 4.0f); knob("drive.tone", 133, "Drive Tone", 7.0f); knob("drive.level", 134, "Drive Level", 5.0f); knob("drive.mix", 135, "Drive Mix", 10.0f);
    on("harmony.on", 140, "Harmony On");
    pick("harmony.type", 141, "Harmony Voices", { "Third Above", "Third Below", "Fifth Above", "Octave Above", "Octave Below", "Third + Fifth", "Thirds Around", "Choir" }, 5); // order of HarmonyType
    knob("harmony.spread", 142, "Harmony Spread", 7.0f); range("harmony.formant", 143, "Harmony Formant", -12.0f, 12.0f, 0.0f, "st", false); knob("harmony.level", 144, "Harmony Level", 5.0f);
    on("robot.on", 150, "Robot On"); pick("robot.type", 151, "Robot Type", { "Talking Synth", "Robot", "Chord Machine", "Whisper", "Talk Box" }, 0); // order of RobotType
    range("robot.pitch", 152, "Robot Pitch", -24.0f, 24.0f, 0.0f, "st", false); knob("robot.tone", 153, "Robot Tone", 5.0f); knob("robot.smear", 154, "Robot Smear", 3.0f); knob("robot.mix", 155, "Robot Mix", 10.0f);
    on("double.on", 160, "Double On"); pick("double.type", 161, "Double Type", { "Tight Double", "Wide Double", "Four Voices", "Slap" }, 0); // kDoubles
    knob("double.loose", 162, "Double Loose", 4.0f); knob("double.width", 163, "Double Width", 8.0f); knob("double.level", 164, "Double Level", 5.0f);
    on("speaker.on", 170, "Speaker On"); pick("speaker.type", 171, "Speaker Type", { "Telephone", "Old Radio", "Megaphone", "Walkie-Talkie", "Worn Cassette" }, 0); // kSpeakers
    knob("speaker.size", 172, "Speaker Size", 5.0f); knob("speaker.dirt", 173, "Speaker Dirt", 4.0f); knob("speaker.crush", 174, "Speaker Crush", 0.0f); knob("speaker.mix", 175, "Speaker Mix", 10.0f);
    on("chop.on", 180, "Chop On"); pick("chop.type", 181, "Chop Type", { "Pulse", "Reverse", "Stutter", "Scratch" }, 2); // order of pedals::ChopType
    pick("chop.rate", 182, "Chop Slice", { "1/2", "1/4", "1/8", "1/8T", "1/16", "1/32" }, 2); // kSliceBeats
    knob("chop.shape", 183, "Chop Shape", 5.0f); knob("chop.mix", 184, "Chop Mix", 10.0f);
    on("mod.on", 190, "Modulation On");
    pick("mod.type", 191, "Modulation Type", { "Chorus", "Flanger", "Phaser", "Tremolo", "Stereo Tremolo", "Scanner Vibrato" }, 0); // order of pedals::ModType
    range("mod.rate", 192, "Modulation Rate", 0.05f, 12.0f, 0.5f, "Hz", true); knob("mod.depth", 193, "Modulation Depth", 5.0f); knob("mod.mix", 194, "Modulation Mix", 5.0f);
    on("delay.on", 200, "Delay On"); range("delay.time", 201, "Delay Time", 20.0f, 1500.0f, 250.0f, "ms", true);
    pick("delay.sync", 202, "Delay Sync", { "Free", "1/4", "1/8 dotted", "1/8", "1/8T", "1/16" }, 0); // kEchoBeats
    knob("delay.feedback", 203, "Delay Feedback", 3.0f); knob("delay.tone", 204, "Delay Tone", 5.0f); knob("delay.duck", 205, "Delay Duck", 0.0f); knob("delay.mix", 206, "Delay Mix", 1.5f);
    pick("delay.mode", 207, "Delay Mode", { "Stereo", "Ping-Pong" }, 0);
    on("reverb.on", 210, "Reverb On"); pick("reverb.type", 211, "Reverb Type", { "Spring", "Room", "Plate", "Hall" }, 2); // order of pedals::ReverbType
    range("reverb.decay", 212, "Reverb Decay", 0.2f, 8.0f, 1.6f, "s", true); knob("reverb.tone", 213, "Reverb Tone", 5.0f); knob("reverb.duck", 214, "Reverb Duck", 0.0f); knob("reverb.mix", 215, "Reverb Mix", 1.5f);
    return s;
}

std::vector<std::pair<std::string, float>> NightrigVocalFx::starterSettings(int voice) {
    std::vector<std::pair<std::string, float>> out;
    const auto& starter = voices()[static_cast<size_t>(voice)].starter;
    for (const auto& s : neutralSpecs()) {
        if (s.numericId < 10 || s.id == "in.gain" || s.id == "out.gain" || s.id == "song.key" || s.id == "song.scale") continue; // the song stays the same
        float v = s.id == "voice.type" ? static_cast<float>(voice) : s.def;
        for (const auto& [id, value] : starter) if (s.id == id) v = value;
        out.emplace_back(s.id, v);
    }
    return out;
}

std::vector<ParamSpec> NightrigVocalFx::makeSpecs() {
    auto specs = neutralSpecs();
    for (const auto& [id, v] : starterSettings(0))
        for (auto& s : specs) if (s.id == id) s.def = v;
    return specs;
}

NightrigVocalFx::NightrigVocalFx() : params_(makeSpecs()), drive_(vocalDriveModels().data(), kNumVocalDrives) {
    auto at = [this](const char* id) { return params_.indexOf(id); };
    idx_.voice = at("voice.type"); idx_.key = at("song.key"); idx_.scale = at("song.scale"); idx_.inGain = at("in.gain"); idx_.outGain = at("out.gain"); idx_.quality = at("quality"); idx_.bypass = at("bypass"); idx_.delta = at("delta"); idx_.match = at("match");
    idx_.cleanOn = at("clean.on"); idx_.cleanLowCut = at("clean.lowcut"); idx_.cleanEss = at("clean.deess"); idx_.cleanPop = at("clean.depop"); idx_.cleanBreath = at("clean.breath"); idx_.cleanGate = at("clean.gate");
    idx_.tuneOn = at("tune.on"); idx_.tuneAmount = at("tune.amount"); idx_.tuneSpeed = at("tune.speed"); idx_.tuneShift = at("tune.shift"); idx_.tuneFormant = at("tune.formant");
    idx_.compOn = at("comp.on"); idx_.compSquash = at("comp.squash"); idx_.compSpeed = at("comp.speed"); idx_.compMix = at("comp.mix"); idx_.compLevel = at("comp.level");
    idx_.driveOn = at("drive.on"); idx_.driveType = at("drive.type"); idx_.driveGain = at("drive.gain"); idx_.driveTone = at("drive.tone"); idx_.driveLevel = at("drive.level"); idx_.driveMix = at("drive.mix");
    idx_.harmonyOn = at("harmony.on"); idx_.harmonyType = at("harmony.type"); idx_.harmonySpread = at("harmony.spread"); idx_.harmonyFormant = at("harmony.formant"); idx_.harmonyLevel = at("harmony.level");
    idx_.robotOn = at("robot.on"); idx_.robotType = at("robot.type"); idx_.robotPitch = at("robot.pitch"); idx_.robotTone = at("robot.tone"); idx_.robotSmear = at("robot.smear"); idx_.robotMix = at("robot.mix");
    idx_.doubleOn = at("double.on"); idx_.doubleType = at("double.type"); idx_.doubleLoose = at("double.loose"); idx_.doubleWidth = at("double.width"); idx_.doubleLevel = at("double.level");
    idx_.speakerOn = at("speaker.on"); idx_.speakerType = at("speaker.type"); idx_.speakerSize = at("speaker.size"); idx_.speakerDirt = at("speaker.dirt"); idx_.speakerCrush = at("speaker.crush"); idx_.speakerMix = at("speaker.mix");
    idx_.chopOn = at("chop.on"); idx_.chopType = at("chop.type"); idx_.chopRate = at("chop.rate"); idx_.chopShape = at("chop.shape"); idx_.chopMix = at("chop.mix"); idx_.modOn = at("mod.on"); idx_.modType = at("mod.type"); idx_.modRate = at("mod.rate"); idx_.modDepth = at("mod.depth"); idx_.modMix = at("mod.mix");
    idx_.delayOn = at("delay.on"); idx_.delayTime = at("delay.time"); idx_.delaySync = at("delay.sync"); idx_.delayFeedback = at("delay.feedback"); idx_.delayTone = at("delay.tone"); idx_.delayDuck = at("delay.duck"); idx_.delayMix = at("delay.mix"); idx_.delayMode = at("delay.mode");
    idx_.reverbOn = at("reverb.on"); idx_.reverbType = at("reverb.type"); idx_.reverbDecay = at("reverb.decay"); idx_.reverbTone = at("reverb.tone"); idx_.reverbDuck = at("reverb.duck"); idx_.reverbMix = at("reverb.mix");
    for (int k = 0; k < kNumVoiceKnobs; ++k) idx_.knob[static_cast<size_t>(k)] = at(kVoiceIds[k]);
}

double NightrigVocalFx::delaySeconds(double bpm) const noexcept {
    const double beats = kEchoBeats[params_.getInt(idx_.delaySync)];
    if (beats <= 0.0) return static_cast<double>(params_.get(idx_.delayTime)) * 0.001;
    double t = beats * 60.0 / (bpm > 0.0 ? bpm : kFallbackBpm);
    while (t > pedals::Delay::kMaxSeconds) t *= 0.5; // very slow songs: stay on the grid
    return t;
}

pedals::DriveSection::Settings NightrigVocalFx::driveSettings() const noexcept {
    return { params_.getInt(idx_.driveType), params_.get(idx_.driveGain), params_.get(idx_.driveTone), params_.get(idx_.driveLevel), params_.get(idx_.driveMix) * 0.1 };
}

double NightrigVocalFx::tailSeconds() const noexcept {
    double tail = 0.13; // drive filters at full gain, flanger and the spread of the reverb
    if (params_.getBool(idx_.harmonyOn)) tail += 0.05;
    if (params_.getBool(idx_.robotOn)) tail += 0.045 * std::pow(40.0, params_.get(idx_.robotSmear) * 0.1);
    if (params_.getBool(idx_.doubleOn)) tail += 0.1;
    if (params_.getBool(idx_.chopOn)) // the slice before, at the slowest tempo
        tail += 2.0 * kSliceBeats[params_.getInt(idx_.chopRate)] * 60.0 / pedals::Chopper::kMinBpm;
    if (params_.getBool(idx_.delayOn) || delayRinging_.load(std::memory_order_relaxed)) tail += pedals::repeatSeconds(delaySeconds(bpm_.load(std::memory_order_relaxed)), params_.get(idx_.delayFeedback) * 0.095);
    if (params_.getBool(idx_.reverbOn) || reverbRinging_.load(std::memory_order_relaxed)) tail += static_cast<double>(params_.get(idx_.reverbDecay));
    return std::min(tail, pedals::kMaxTailSeconds);
}

void NightrigVocalFx::prepare(double sampleRate, int maxBlockSize, int numChannels) {
    sr_ = sampleRate;
    maxBlock_ = std::max(1, maxBlockSize);
    channels_ = std::clamp(numChannels, 1, 2);
    tuneDelay_ = static_cast<int>(std::lround(PitchHead::kDelaySeconds * sr_));
    for (auto* s : { &inGain_, &outGain_, &tuneMix_ }) s->prepare(sr_, 0.030);
    for (auto& d : duck_) d.prepare(sr_, 0.030);
    for (auto& l : dryLines_) l.prepare(tuneDelay_ + 2);
    dry_.assign(static_cast<size_t>(channels_), std::vector<float>(static_cast<size_t>(maxBlock_), 0.0f));
    monoKey_.prepare(sr_); keyDelay_.prepare(tuneDelay_ + drive_.latency() + 4);
    clean_.prepare(sr_); tracker_.prepare(sr_); memory_.prepare(static_cast<int>(0.1 * sr_));
    harmonies_.prepare(sr_); tone_.prepare(sr_); harmonyTone_.prepare(sr_); comp_.prepare(sr_); drive_.prepare(sr_);
    robot_.prepare(sr_); double_.prepare(sr_); speaker_.prepare(sr_); chop_.prepare(sr_); mod_.prepare(sr_);
    ducker_.prepare(sr_); delay_.prepare(sr_); reverb_.prepare(sr_);
    output_.prepare(sr_, maxBlock_, channels_, drive_.latency());
    reset();
}

void NightrigVocalFx::reset() noexcept {
    const auto on = [this](int i) { return params_.getBool(i); };
    inGain_.setImmediate(dbToGain(params_.get(idx_.inGain)));
    outGain_.setImmediate(dbToGain(params_.get(idx_.outGain)));
    tuneOn_.store(on(idx_.tuneOn), std::memory_order_relaxed);
    tuneMix_.setImmediate(on(idx_.tuneOn) ? 1.0f : 0.0f);
    duck_[0].setImmediate(params_.get(idx_.delayDuck) * 0.095f);
    duck_[1].setImmediate(params_.get(idx_.reverbDuck) * 0.095f);
    for (auto& l : dryLines_) l.clear();
    clean_.reset(on(idx_.cleanOn));
    monoKey_.reset(); keyDelay_.clear();
    tracker_.reset(); memory_.clear(); tune_.reset();
    harmonies_.reset(on(idx_.harmonyOn));
    tone_.reset(); harmonyTone_.reset();
    comp_.reset(on(idx_.compOn));
    drive_.reset(on(idx_.driveOn), static_cast<QualityMode>(params_.getInt(idx_.quality)), driveSettings());
    robot_.reset(on(idx_.robotOn));
    double_.reset(on(idx_.doubleOn), params_.getInt(idx_.doubleType));
    speaker_.reset(on(idx_.speakerOn), params_.getInt(idx_.speakerType));
    chop_.reset(on(idx_.chopOn), params_.getInt(idx_.chopType));
    mod_.reset(on(idx_.modOn), params_.getInt(idx_.modType));
    ducker_.reset();
    delay_.reset(on(idx_.delayOn), delaySeconds(bpm_.load(std::memory_order_relaxed)));
    reverb_.reset(on(idx_.reverbOn), params_.getInt(idx_.reverbType));
    output_.reset();
    output_.snapTo(on(idx_.bypass), on(idx_.delta));
    output_.setLatency(drive_.latency());
}

void NightrigVocalFx::process(ProcessContext& ctx) noexcept {
    ScopedNoDenormals noDenormals;
    const int nch = std::min(ctx.numChannels, channels_);
    if (nch <= 0 || ctx.numSamples <= 0 || maxBlock_ == 0) return;
    bpm_.store(pedals::beatAt(ctx, 0, sr_).bpm, std::memory_order_relaxed);
    for (int done = 0; done < ctx.numSamples;) {
        const int n = std::min(maxBlock_, ctx.numSamples - done);
        float* ch[2] = { ctx.channels[0] + done, nch > 1 ? ctx.channels[1] + done : nullptr };
        float* dry[2] = { dry_[0].data(), nch > 1 ? dry_[1].data() : nullptr };
        for (int c = 0; c < nch; ++c) sanitizeBuffer(ch[c], n);
        const bool tuned = params_.getBool(idx_.tuneOn);
        tuneOn_.store(tuned, std::memory_order_relaxed);
        for (int start = 0; start < n; start += kChunk) {
            const int m = std::min(kChunk, n - start);
            tuneMix_.setTarget(tuned ? 1.0f : 0.0f);
            auto mix = tuneMix_; // the chunk below takes the same steps
            for (int i = start; i < start + m; ++i) {
                const float t = mix.next();
                for (int c = 0; c < nch; ++c) {
                    auto& line = dryLines_[static_cast<size_t>(c)];
                    line.push(ch[c][i]);
                    dry[c][i] = t <= 0.0f ? ch[c][i] : t >= 1.0f ? line.at(tuneDelay_) : ch[c][i] + t * (line.at(tuneDelay_) - ch[c][i]);
                }
            }
            float* part[2] = { ch[0] + start, nch > 1 ? ch[1] + start : nullptr };
            // The host hears this chunk latencySamples() earlier than it is made.
            beat_ = pedals::beatAt(ctx, done + start - latencySamples(), sr_);
            processChunk(part, nch, m);
        }
        output_.captureDry(dry, nch, n);
        output_.finish(ch, nch, n, params_.getBool(idx_.bypass), params_.getBool(idx_.delta), params_.getBool(idx_.match));
        done += n;
    }
}

void NightrigVocalFx::processChunk(float* const* ch, int nch, int n) noexcept {
    const auto p = [this](int i) { return static_cast<double>(params_.get(i)); };
    const auto on = [this](int i) { return params_.getBool(i); };
    const auto semitones = [](double st) { return std::exp2(st / 12.0); };
    std::array<std::array<double, kChunk>, 2> buffer, choir, sung;
    double* x[2] = { buffer[0].data(), buffer[1].data() };
    double* others[2] = { choir[0].data(), choir[1].data() };
    double* shifted[2] = { sung[0].data(), sung[1].data() };
    std::array<double, kChunk> key, gain;
    std::array<float, kChunk> presence, echoGain, spaceGain;

    inGain_.setTarget(dbToGain(params_.get(idx_.inGain)));
    outGain_.setTarget(dbToGain(params_.get(idx_.outGain)));
    float inPeak = 0.0f, outPeak = 0.0f;
    for (int i = 0; i < n; ++i) {
        const float g = inGain_.next();
        for (int c = 0; c < nch; ++c) { const float v = ch[c][i] * g; x[c][i] = static_cast<double>(v); inPeak = std::max(inPeak, std::fabs(v)); }
    }
    clean_.process(x, nch, n, on(idx_.cleanOn), tracker_.latest().voiced(),
                   { p(idx_.cleanLowCut), p(idx_.cleanEss) * 0.1, p(idx_.cleanPop) * 0.1, p(idx_.cleanBreath) * 0.1, p(idx_.cleanGate) });

    // Everything that sings along listens to the cleaned voice.
    const int songKey = params_.getInt(idx_.key);
    const auto scale = static_cast<Scale>(params_.getInt(idx_.scale));
    const double slowness = 1.0 - p(idx_.tuneSpeed) * 0.1;
    const PitchTracker::Settings correction{ songKey, scale, p(idx_.tuneAmount) * 0.1, 0.4 * slowness * slowness };
    for (int i = 0; i < n; ++i) {
        const double right = nch > 1 ? x[1][i] : x[0][i];
        const double mono = nch > 1 ? monoKey_.process(x[0][i], right) : x[0][i];
        memory_.push(x[0][i], right, mono);
        tracker_.push(mono, memory_.end(), correction);
        keyDelay_.push(static_cast<float>(mono));
        key[static_cast<size_t>(i)] = keyDelay_.at(latencySamples());
    }
    const bool tuned = on(idx_.tuneOn), choirOn = on(idx_.harmonyOn);
    // The robot gets the voice late when Tune is on, so it needs the note from back then.
    const auto heard = tuned ? tracker_.at(static_cast<double>(memory_.end() - tuneDelay_)) : tracker_.latest();
    const double level = p(idx_.harmonyLevel) * 0.2;
    const bool singing = harmonies_.process(memory_, tracker_, others, nch, n, choirOn,
                                            { params_.getInt(idx_.harmonyType), p(idx_.harmonySpread) * 0.1, semitones(p(idx_.harmonyFormant)), 0.6 * level * level, tuned, songKey, scale });
    if (tuned || tuneMix_.isSmoothing()) {
        tune_.process(memory_, tracker_, n, tuneDelay_, { p(idx_.tuneShift), semitones(p(idx_.tuneFormant)), 0, true, songKey, scale }, sr_, shifted, nch);
        for (int i = 0; i < n; ++i) { const auto t = static_cast<double>(tuneMix_.next()); for (int c = 0; c < nch; ++c) x[c][i] += t * (shifted[c][i] - x[c][i]); }
    } else {
        tune_.reset();
    }

    const int voice = params_.getInt(idx_.voice);
    const VoiceTone::Knobs knobs = { p(idx_.knob[0]), p(idx_.knob[1]), p(idx_.knob[2]), p(idx_.knob[3]), p(idx_.knob[4]) };
    tone_.process(x, nch, n, voice, knobs);
    comp_.process(x, nch, n, on(idx_.compOn), { p(idx_.compSquash), p(idx_.compSpeed), p(idx_.compMix) * 0.1, p(idx_.compLevel) }, gain.data());
    drive_.process(x, nch, n, on(idx_.driveOn), static_cast<QualityMode>(params_.getInt(idx_.quality)), driveSettings());
    if (singing) { // the harmonies share the tone and the level rides of the lead but not its distortion
        harmonyTone_.process(others, nch, n, voice, knobs);
        for (int c = 0; c < nch; ++c) for (int i = 0; i < n; ++i) x[c][i] += gain[static_cast<size_t>(i)] * others[c][i];
    } else {
        harmonyTone_.reset();
    }
    for (int c = 0; c < nch; ++c) for (int i = 0; i < n; ++i) ch[c][i] = sanitize(static_cast<float>(x[c][i]));

    robot_.process(ch, nch, n, on(idx_.robotOn), heard, { params_.getInt(idx_.robotType), p(idx_.robotPitch), p(idx_.robotTone) * 0.1, p(idx_.robotSmear) * 0.1, p(idx_.robotMix) * 0.1, songKey, scale });
    const double copies = p(idx_.doubleLevel) * 0.2;
    double_.process(ch, nch, n, on(idx_.doubleOn), params_.getInt(idx_.doubleType), p(idx_.doubleLoose) * 0.1, p(idx_.doubleWidth) * 0.1, 0.6 * copies * copies);
    speaker_.process(ch, nch, n, on(idx_.speakerOn), params_.getInt(idx_.speakerType), p(idx_.speakerSize) * 0.1, p(idx_.speakerDirt) * 0.1, p(idx_.speakerCrush) * 0.1, p(idx_.speakerMix) * 0.1);
    chop_.process(ch, nch, n, on(idx_.chopOn), params_.getInt(idx_.chopType), kSliceBeats[params_.getInt(idx_.chopRate)], p(idx_.chopShape) * 0.1, p(idx_.chopMix) * 0.1, beat_);
    mod_.process(ch, nch, n, on(idx_.modOn), params_.getInt(idx_.modType), p(idx_.modRate), p(idx_.modDepth) * 0.1, p(idx_.modMix) * 0.1);

    ducker_.listen(key.data(), presence.data(), n);
    duck_[0].setTarget(params_.get(idx_.delayDuck) * 0.095f);
    duck_[1].setTarget(params_.get(idx_.reverbDuck) * 0.095f);
    for (size_t i = 0; i < static_cast<size_t>(n); ++i) { echoGain[i] = 1.0f - duck_[0].next() * presence[i]; spaceGain[i] = 1.0f - duck_[1].next() * presence[i]; }
    delay_.process(ch, nch, n, on(idx_.delayOn), delaySeconds(beat_.bpm), p(idx_.delayFeedback) * 0.095, p(idx_.delayTone) * 0.1, p(idx_.delayMix) * 0.1, params_.getInt(idx_.delayMode) == 1, echoGain.data());
    reverb_.process(ch, nch, n, on(idx_.reverbOn), params_.getInt(idx_.reverbType), p(idx_.reverbDecay), p(idx_.reverbTone) * 0.1, p(idx_.reverbMix) * 0.1, spaceGain.data());

    delayRinging_.store(delay_.ringing(), std::memory_order_relaxed);
    reverbRinging_.store(reverb_.ringing(), std::memory_order_relaxed);
    reduction_.store(on(idx_.compOn) ? static_cast<float>(comp_.reductionDb()) : 0.0f, std::memory_order_relaxed);
    ess_.store(static_cast<float>(clean_.essDb()), std::memory_order_relaxed);
    sung_.store(heard.voiced() ? static_cast<float>(heard.note) : 0.0f, std::memory_order_relaxed);
    tuned_.store(heard.voiced() ? static_cast<float>(heard.note + (tuned ? heard.correction + p(idx_.tuneShift) : 0.0)) : 0.0f, std::memory_order_relaxed);

    for (int i = 0; i < n; ++i) {
        const float g = outGain_.next();
        for (int c = 0; c < nch; ++c) { ch[c][i] *= g; outPeak = std::max(outPeak, std::fabs(ch[c][i])); }
    }
    if (inPeak > inPeak_.load(std::memory_order_relaxed)) inPeak_.store(inPeak, std::memory_order_relaxed);
    if (outPeak > outPeak_.load(std::memory_order_relaxed)) outPeak_.store(outPeak, std::memory_order_relaxed);
}

} // namespace nightrig::vocalfx

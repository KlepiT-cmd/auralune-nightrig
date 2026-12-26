#include "nightrig/amp/NightrigAmp.h"
#include "nightrig/core/Platform.h"

#include <algorithm>
#include <cmath>

namespace nightrig::amp {

static constexpr const char* kKnobIds[kNumKnobs] = { "amp.gain", "amp.gain2", "amp.bass", "amp.mid", "amp.treble",
                                                     "amp.presence", "amp.depth", "amp.master", "amp.cut" };
static constexpr const char* kKnobNames[kNumKnobs] = { "Gain", "Gain 2", "Bass", "Middle", "Treble", "Presence", "Depth", "Master", "Cut" };

const char* NightrigAmp::knobId(int knob) noexcept { return kKnobIds[knob]; }

// IDs and numeric IDs are STABLE FOREVER (CLAUDE.md §6). New heads and
// cabinets are appended to the choice lists; "User IR" keeps its own index.
std::vector<ParamSpec> NightrigAmp::makeSpecs() {
    std::vector<ParamSpec> s;
    std::vector<std::string> heads, cabs = { "Matched to Head" };
    for (const auto& h : headModels()) heads.emplace_back(h.archetype);
    for (int i = 0; i < kNumCabs; ++i) cabs.emplace_back(cabSpec(i).name);
    cabs.emplace_back("User IR");
    const int def = 3; // British Crunch 68

    s.push_back(ParamSpec::choice("quality", 3, "Quality", { "Eco", "Normal", "Ultra" }, 1));
    s.push_back(ParamSpec::boolean("bypass", 4, "Bypass", false));
    s.push_back(ParamSpec::boolean("delta", 5, "Delta Listen", false));
    s.push_back(ParamSpec::boolean("match", 6, "Loudness Match", false));
    s.push_back(ParamSpec::choice("amp.head", 10, "Amp Head", heads, def));
    s.push_back(ParamSpec::choice("amp.mode", 11, "Amp Channel", { "A", "B", "C" }, 0));
    for (int k = 0; k < kNumKnobs; ++k)
        s.push_back(ParamSpec::floating(kKnobIds[k], 20 + k, kKnobNames[k], 0.0f, 10.0f,
                                        headModels()[def].defaults[static_cast<size_t>(k)]));
    s.push_back(ParamSpec::boolean("amp.bright", 40, "Bright", false));
    s.push_back(ParamSpec::floating("amp.sag", 41, "Sag", 0.0f, 10.0f, 5.0f));
    s.push_back(ParamSpec::floating("amp.bias", 42, "Bias", 0.0f, 10.0f, 5.0f));
    s.push_back(ParamSpec::floating("in.gain", 50, "Input Trim", -24.0f, 24.0f, 0.0f, "dB"));
    s.push_back(ParamSpec::choice("in.source", 51, "Input Source", { "Input 1 (Left)", "Input 2 (Right)", "Sum 1+2" }, 0));
    s.push_back(ParamSpec::floating("gate.threshold", 52, "Gate Threshold", -90.0f, -20.0f, -90.0f, "dB"));
    s.push_back(ParamSpec::boolean("cab.on", 60, "Cabinet On", true));
    s.push_back(ParamSpec::choice("cab.type", 61, "Cabinet", cabs, 0));
    s.push_back(ParamSpec::choice("cab.mic", 62, "Microphone", { "Dynamic", "Ribbon", "Condenser" }, 0));
    s.push_back(ParamSpec::floating("cab.position", 63, "Mic Position", 0.0f, 10.0f, 3.0f));
    s.push_back(ParamSpec::floating("cab.distance", 64, "Mic Distance", 0.0f, 10.0f, 2.0f));
    s.push_back(ParamSpec::floating("cab.room", 65, "Room", 0.0f, 10.0f, 2.0f));
    s.push_back(ParamSpec::floating("out.gain", 70, "Output Gain", -24.0f, 24.0f, 0.0f, "dB"));
    s.push_back(ParamSpec::boolean("comp.on", 100, "Compressor On", false));
    s.push_back(ParamSpec::floating("comp.sustain", 101, "Compressor Sustain", 0.0f, 10.0f, 4.0f));
    s.push_back(ParamSpec::floating("comp.level", 102, "Compressor Level", 0.0f, 10.0f, 5.0f));
    s.push_back(ParamSpec::boolean("wah.on", 110, "Wah On", false));
    s.push_back(ParamSpec::choice("wah.mode", 111, "Wah Mode", { "Auto", "Pedal" }, 0));
    s.push_back(ParamSpec::floating("wah.position", 112, "Wah Position", 0.0f, 10.0f, 2.0f));
    s.push_back(ParamSpec::floating("wah.sense", 113, "Wah Sensitivity", 0.0f, 10.0f, 5.0f));
    std::vector<std::string> drives;
    for (const auto& d : pedals::driveModels()) drives.emplace_back(d.name);
    s.push_back(ParamSpec::boolean("drive.on", 120, "Drive On", false));
    s.push_back(ParamSpec::choice("drive.type", 121, "Drive Pedal", drives, 1));
    s.push_back(ParamSpec::floating("drive.gain", 122, "Drive Amount", 0.0f, 10.0f, 5.0f));
    s.push_back(ParamSpec::floating("drive.tone", 123, "Drive Tone", 0.0f, 10.0f, 5.0f));
    s.push_back(ParamSpec::floating("drive.level", 124, "Drive Level", 0.0f, 10.0f, 5.0f));
    s.push_back(ParamSpec::boolean("mod.on", 130, "Modulation On", false));
    s.push_back(ParamSpec::choice("mod.type", 131, "Modulation Type", { "Chorus", "Flanger", "Phaser", "Tremolo" }, 0));
    s.push_back(ParamSpec::floating("mod.rate", 132, "Modulation Rate", 0.05f, 12.0f, 0.8f, "Hz", true));
    s.push_back(ParamSpec::floating("mod.depth", 133, "Modulation Depth", 0.0f, 10.0f, 5.0f));
    s.push_back(ParamSpec::floating("mod.mix", 134, "Modulation Mix", 0.0f, 10.0f, 7.0f));
    s.push_back(ParamSpec::boolean("delay.on", 140, "Delay On", false));
    s.push_back(ParamSpec::floating("delay.time", 141, "Delay Time", 20.0f, 1500.0f, 380.0f, "ms", true));
    s.push_back(ParamSpec::floating("delay.feedback", 142, "Delay Feedback", 0.0f, 10.0f, 3.5f));
    s.push_back(ParamSpec::floating("delay.tone", 143, "Delay Tone", 0.0f, 10.0f, 5.0f));
    s.push_back(ParamSpec::floating("delay.mix", 144, "Delay Mix", 0.0f, 10.0f, 2.0f));
    s.push_back(ParamSpec::choice("delay.mode", 145, "Delay Mode", { "Stereo", "Ping-Pong" }, 0));
    s.push_back(ParamSpec::boolean("reverb.on", 150, "Reverb On", false));
    s.push_back(ParamSpec::choice("reverb.type", 151, "Reverb Type", { "Spring", "Room", "Plate", "Hall" }, 0));
    s.push_back(ParamSpec::floating("reverb.decay", 152, "Reverb Decay", 0.2f, 8.0f, 1.8f, "s", true));
    s.push_back(ParamSpec::floating("reverb.tone", 153, "Reverb Tone", 0.0f, 10.0f, 5.0f));
    s.push_back(ParamSpec::floating("reverb.mix", 154, "Reverb Mix", 0.0f, 10.0f, 2.0f));
    return s;
}

NightrigAmp::NightrigAmp() : params_(makeSpecs()) {
    auto at = [this](const char* id) { return params_.indexOf(id); };
    idx_.head = at("amp.head"); idx_.mode = at("amp.mode"); idx_.bright = at("amp.bright"); idx_.sag = at("amp.sag"); idx_.bias = at("amp.bias");
    idx_.inGain = at("in.gain"); idx_.inSource = at("in.source"); idx_.gate = at("gate.threshold");
    idx_.cabOn = at("cab.on"); idx_.cab = at("cab.type"); idx_.mic = at("cab.mic"); idx_.micPos = at("cab.position");
    idx_.micDist = at("cab.distance"); idx_.room = at("cab.room"); idx_.outGain = at("out.gain");
    idx_.quality = at("quality"); idx_.bypass = at("bypass"); idx_.delta = at("delta"); idx_.match = at("match");
    for (int k = 0; k < kNumKnobs; ++k) idx_.knobs[static_cast<size_t>(k)] = at(kKnobIds[k]);
    idx_.compOn = at("comp.on"); idx_.compSustain = at("comp.sustain"); idx_.compLevel = at("comp.level");
    idx_.wahOn = at("wah.on"); idx_.wahMode = at("wah.mode"); idx_.wahPosition = at("wah.position"); idx_.wahSense = at("wah.sense");
    idx_.driveOn = at("drive.on"); idx_.driveType = at("drive.type"); idx_.driveGain = at("drive.gain"); idx_.driveTone = at("drive.tone"); idx_.driveLevel = at("drive.level");
    idx_.modOn = at("mod.on"); idx_.modType = at("mod.type"); idx_.modRate = at("mod.rate"); idx_.modDepth = at("mod.depth"); idx_.modMix = at("mod.mix");
    idx_.delayOn = at("delay.on"); idx_.delayTime = at("delay.time"); idx_.delayFeedback = at("delay.feedback"); idx_.delayTone = at("delay.tone");
    idx_.delayMix = at("delay.mix"); idx_.delayMode = at("delay.mode");
    idx_.reverbOn = at("reverb.on"); idx_.reverbType = at("reverb.type"); idx_.reverbDecay = at("reverb.decay"); idx_.reverbTone = at("reverb.tone"); idx_.reverbMix = at("reverb.mix");
}

double NightrigAmp::tailSeconds() const noexcept {
    double tail = 0.15; // the cabinet
    if (params_.getBool(idx_.delayOn) || delayRinging_.load(std::memory_order_relaxed)) tail += pedals::repeatSeconds(params_.get(idx_.delayTime) * 0.001, params_.get(idx_.delayFeedback) * 0.095);
    if (params_.getBool(idx_.reverbOn) || reverbRinging_.load(std::memory_order_relaxed)) tail += params_.get(idx_.reverbDecay);
    return std::min(tail, pedals::kMaxTailSeconds);
}

DriveSettings NightrigAmp::driveSettings() const noexcept {
    return { params_.getBool(idx_.driveOn), params_.getInt(idx_.driveType), params_.get(idx_.driveGain), params_.get(idx_.driveTone), params_.get(idx_.driveLevel) };
}

void NightrigAmp::processSpace(float* const* ch, int nch, int n) noexcept {
    const auto p = [this](int i) { return static_cast<double>(params_.get(i)); };
    mod_.process(ch, nch, n, params_.getBool(idx_.modOn), params_.getInt(idx_.modType), p(idx_.modRate), p(idx_.modDepth) * 0.1, p(idx_.modMix) * 0.1);
    delay_.process(ch, nch, n, params_.getBool(idx_.delayOn), p(idx_.delayTime) * 0.001, p(idx_.delayFeedback) * 0.095, p(idx_.delayTone) * 0.1,
                   p(idx_.delayMix) * 0.1, params_.getInt(idx_.delayMode) == 1);
    reverb_.process(ch, nch, n, params_.getBool(idx_.reverbOn), params_.getInt(idx_.reverbType), p(idx_.reverbDecay), p(idx_.reverbTone) * 0.1, p(idx_.reverbMix) * 0.1);
    delayRinging_.store(delay_.ringing(), std::memory_order_relaxed);
    reverbRinging_.store(reverb_.ringing(), std::memory_order_relaxed);
}

void NightrigAmp::prepare(double sampleRate, int maxBlockSize, int numChannels) {
    sr_ = sampleRate;
    maxBlock_ = std::max(1, maxBlockSize);
    channels_ = std::clamp(numChannels, 1, 2);

    factor_ = oversamplingFactor(static_cast<QualityMode>(params_.getInt(idx_.quality)), sr_);
    engine_.prepare(sr_, kControlInterval, factor_);
    for (auto& k : knobs_) k.prepare(sr_, 0.030);
    for (auto* s : { &inGain_, &outGain_, &sag_, &bias_, &bright_ }) s->prepare(sr_, 0.030);
    cabMix_.prepare(sr_, 0.015);
    switchFade_.prepare(sr_, 0.010);
    output_.prepare(sr_, maxBlock_, channels_, 64);
    comp_.prepare(sr_); wah_.prepare(sr_); mod_.prepare(sr_); delay_.prepare(sr_); reverb_.prepare(sr_);

    const auto n = static_cast<size_t>(maxBlock_);
    in_.assign(kControlInterval, 0.0); driven_.assign(kControlInterval, 0.0);
    mono_.assign(n, 0.0f);
    for (auto& w : wet_) w.assign(n, 0.0f);

    gate_.prepare(sr_);
    cab_.prepare(sr_, channels_);
    updateNonRealtime();
    cab_.consume();
    reset();
}

void NightrigAmp::reset() noexcept {
    for (int k = 0; k < kNumKnobs; ++k) knobs_[static_cast<size_t>(k)].setImmediate(params_.get(idx_.knobs[static_cast<size_t>(k)]));
    inGain_.setImmediate(dbToGain(params_.get(idx_.inGain)));
    outGain_.setImmediate(dbToGain(params_.get(idx_.outGain)));
    sag_.setImmediate(params_.get(idx_.sag) * 0.1f);
    bias_.setImmediate(params_.get(idx_.bias) * 0.1f);
    bright_.setImmediate(params_.getBool(idx_.bright) ? 1.0f : 0.0f);
    source_ = params_.getInt(idx_.inSource);
    warmUp_ = 0;
    cabMix_.setImmediate(params_.getBool(idx_.cabOn) ? 1.0f : 0.0f);
    switchFade_.setImmediate(1.0f);
    factor_ = oversamplingFactor(static_cast<QualityMode>(params_.getInt(idx_.quality)), sr_);
    engine_.setOversampling(factor_);
    engine_.select(params_.getInt(idx_.head), params_.getInt(idx_.mode));
    engine_.resetDrive(driveSettings());
    comp_.reset(params_.getBool(idx_.compOn));
    wah_.reset(params_.getBool(idx_.wahOn));
    mod_.reset(params_.getBool(idx_.modOn), params_.getInt(idx_.modType));
    delay_.reset(params_.getBool(idx_.delayOn), params_.get(idx_.delayTime) * 0.001);
    reverb_.reset(params_.getBool(idx_.reverbOn), params_.getInt(idx_.reverbType));
    cab_.reset();
    gate_.reset();
    output_.reset();
    output_.snapTo(params_.getBool(idx_.bypass), params_.getBool(idx_.delta));
    output_.setLatency(engine_.latencySamples());
    latency_.store(engine_.latencySamples(), std::memory_order_release);
}

int NightrigAmp::resolvedCab() const noexcept {
    const int c = params_.getInt(idx_.cab);
    return c == kCabMatched ? headModels()[static_cast<size_t>(params_.getInt(idx_.head))].cabinet : c - 1;
}

bool NightrigAmp::updateNonRealtime() {
    const int cab = resolvedCab();
    const auto p = [this](int i) { return static_cast<double>(params_.get(i)); };
    return cab_.update(cab, cabSpec(cab), params_.getInt(idx_.cab) == kCabUser,
                       { params_.getInt(idx_.mic), p(idx_.micPos) * 0.1, p(idx_.micDist) * 0.1, p(idx_.room) * 0.1 });
}

// Head, channel, quality and input changes: fade out, switch while silent, let the
// filters settle, fade in.
void NightrigAmp::updateSelection() noexcept {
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
    warmUp_ = engine_.latencySamples() + static_cast<int>(0.005 * sr_);
}

void NightrigAmp::process(ProcessContext& ctx) noexcept {
    ScopedNoDenormals noDenormals;
    const int nch = std::min(ctx.numChannels, channels_);
    if (nch <= 0 || ctx.numSamples <= 0 || maxBlock_ == 0) return;
    for (int done = 0; done < ctx.numSamples;) {
        const int n = std::min(maxBlock_, ctx.numSamples - done);
        float* ch[2] = { ctx.channels[0] + done, nch > 1 ? ctx.channels[1] + done : nullptr };
        processChunk(ch, nch, n);
        done += n;
    }
}

void NightrigAmp::processChunk(float* const* ch, int nch, int n) noexcept {
    for (int c = 0; c < nch; ++c) sanitizeBuffer(ch[c], n);
    output_.captureDry(ch, nch, n);
    cab_.consume();

    inGain_.setTarget(dbToGain(params_.get(idx_.inGain)));
    outGain_.setTarget(dbToGain(params_.get(idx_.outGain)));
    sag_.setTarget(params_.get(idx_.sag) * 0.1f);
    bias_.setTarget(params_.get(idx_.bias) * 0.1f);
    bright_.setTarget(params_.getBool(idx_.bright) ? 1.0f : 0.0f);
    cabMix_.setTarget(params_.getBool(idx_.cabOn) ? 1.0f : 0.0f);
    for (int k = 0; k < kNumKnobs; ++k) knobs_[static_cast<size_t>(k)].setTarget(params_.get(idx_.knobs[static_cast<size_t>(k)]));

    float inPeak = 0.0f, outPeak = 0.0f;
    for (int start = 0, len = 0; start < n; start += len) {
        updateSelection();
        // A step ends with the fade or the warm-up, so that a switch sounds the same at any block size.
        len = std::min(kControlInterval, n - start);
        if (switchFade_.isSmoothing()) len = std::min(len, switchFade_.remaining());
        if (warmUp_ > 0) { len = std::min(len, warmUp_); warmUp_ -= len; }
        const auto& mode = headModels()[static_cast<size_t>(engine_.head())].modes[static_cast<size_t>(engine_.mode())];
        const double trim = dbToGain(mode.trimDb);
        for (int i = 0; i < len; ++i) {
            const float l = ch[0][start + i], r = nch > 1 ? ch[1][start + i] : l;
            const float x = (source_ == 0 ? l : source_ == 1 ? r : 0.5f * (l + r)) * inGain_.next();
            inPeak = std::max(inPeak, std::fabs(x));
            in_[static_cast<size_t>(i)] = x * gate_.gain(x, params_.get(idx_.gate));
        }
        comp_.process(in_.data(), len, params_.getBool(idx_.compOn), params_.get(idx_.compSustain), params_.get(idx_.compLevel));
        wah_.process(in_.data(), len, params_.getBool(idx_.wahOn), params_.getInt(idx_.wahMode) == 1, params_.get(idx_.wahPosition), params_.get(idx_.wahSense));
        Panel panel;
        for (size_t k = 0; k < knobs_.size(); ++k) panel.knobs[k] = knobs_[k].skip(len);
        panel.bright = bright_.skip(len);
        panel.sag = sag_.skip(len);
        panel.bias = bias_.skip(len);
        engine_.process(in_.data(), driven_.data(), len, panel, driveSettings());
        for (int i = 0; i < len; ++i) {
            const float f = switchFade_.next();
            mono_[static_cast<size_t>(start + i)] = sanitize(static_cast<float>(driven_[static_cast<size_t>(i)] * trim)) * f * f * (3.0f - 2.0f * f);
        }
    }

    for (int c = 0; c < nch; ++c) cab_.process(c, mono_.data(), wet_[static_cast<size_t>(c)].data(), n);
    for (int i = 0; i < n; ++i) {
        const float m = cabMix_.next(), direct = mono_[static_cast<size_t>(i)];
        for (int c = 0; c < nch; ++c) ch[c][i] = direct + m * (wet_[static_cast<size_t>(c)][static_cast<size_t>(i)] - direct);
    }
    for (int start = 0; start < n; start += kControlInterval) {
        float* part[2] = { ch[0] + start, nch > 1 ? ch[1] + start : nullptr };
        processSpace(part, nch, std::min(kControlInterval, n - start));
    }
    for (int i = 0; i < n; ++i) {
        const float g = outGain_.next();
        for (int c = 0; c < nch; ++c) {
            const float y = ch[c][i] * g;
            ch[c][i] = y;
            outPeak = std::max(outPeak, std::fabs(y));
        }
    }
    if (inPeak > inPeak_.load(std::memory_order_relaxed)) inPeak_.store(inPeak, std::memory_order_relaxed);
    if (outPeak > outPeak_.load(std::memory_order_relaxed)) outPeak_.store(outPeak, std::memory_order_relaxed);
    output_.finish(ch, nch, n, params_.getBool(idx_.bypass), params_.getBool(idx_.delta), params_.getBool(idx_.match));
}

} // namespace nightrig::amp

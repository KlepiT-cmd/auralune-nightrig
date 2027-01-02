#include "nightrig/eq/NightrigEq.h"
#include "nightrig/core/Platform.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace nightrig::eq {

int linearKernelLength(QualityMode q) noexcept {
    switch (q) { case QualityMode::Eco: return 2048; case QualityMode::Ultra: return 8192; default: return 4096; }
}

int coefficientInterval(QualityMode q) noexcept {
    switch (q) { case QualityMode::Eco: return 32; case QualityMode::Ultra: return 4; default: return 16; }
}

static int lengthIndex(int len) noexcept { return len == 2048 ? 0 : (len == 4096 ? 1 : 2); }

// ---------------------------------------------------------------------------
// Parameters. IDs and numeric IDs are STABLE FOREVER (CLAUDE.md §6).
// Global: 1..99. Band n (1..8): 100*n + k.
// ---------------------------------------------------------------------------
std::vector<ParamSpec> NightrigEq::makeSpecs() {
    std::vector<ParamSpec> s;
    s.push_back(ParamSpec::floating("out.gain", 1, "Output Gain", -24.0f, 24.0f, 0.0f, "dB"));
    s.push_back(ParamSpec::choice("eq.phase", 2, "Phase Mode", { "Minimum Phase", "Linear Phase" }, 0));
    s.push_back(ParamSpec::choice("quality", 3, "Quality", { "Eco", "Normal", "Ultra" }, 1));
    s.push_back(ParamSpec::boolean("bypass", 4, "Bypass", false));
    s.push_back(ParamSpec::boolean("delta", 5, "Delta Listen", false));
    s.push_back(ParamSpec::boolean("match", 6, "Loudness Match", false));
    s.push_back(ParamSpec::choice("analyser", 7, "Analyser", { "Off", "Pre", "Post" }, 2));

    const std::vector<std::string> types = { "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Notch", "Band Pass" };
    const int defType[kNumBands] = { 3, 1, 0, 0, 0, 0, 2, 4 };
    const float defFreq[kNumBands] = { 30.0f, 80.0f, 200.0f, 500.0f, 1200.0f, 3000.0f, 8000.0f, 18000.0f };
    for (int b = 0; b < kNumBands; ++b) {
        const int n = b + 1, base = 100 * n;
        const std::string p = "b" + std::to_string(n) + ".", nm = "Band " + std::to_string(n) + " ";
        s.push_back(ParamSpec::boolean(p + "on", base + 1, nm + "On", false));
        s.push_back(ParamSpec::choice(p + "type", base + 2, nm + "Type", types, defType[b]));
        s.push_back(ParamSpec::floating(p + "freq", base + 3, nm + "Frequency", 20.0f, 20000.0f, defFreq[b], "Hz", true));
        s.push_back(ParamSpec::floating(p + "gain", base + 4, nm + "Gain", -30.0f, 30.0f, 0.0f, "dB"));
        s.push_back(ParamSpec::floating(p + "q", base + 5, nm + "Q", 0.1f, 18.0f, 0.707f, "", true));
        s.push_back(ParamSpec::choice(p + "slope", base + 6, nm + "Slope", { "12 dB/oct", "24 dB/oct", "36 dB/oct", "48 dB/oct" }, 0));
        s.push_back(ParamSpec::choice(p + "place", base + 7, nm + "Placement", { "Stereo", "Mid", "Side" }, 0));
        s.push_back(ParamSpec::boolean(p + "dyn", base + 8, nm + "Dynamic", false));
        s.push_back(ParamSpec::floating(p + "dyn.thr", base + 9, nm + "Dyn Threshold", -60.0f, 0.0f, -24.0f, "dB"));
        s.push_back(ParamSpec::floating(p + "dyn.range", base + 10, nm + "Dyn Range", -24.0f, 24.0f, -6.0f, "dB"));
        s.push_back(ParamSpec::floating(p + "dyn.ratio", base + 11, nm + "Dyn Ratio", 1.0f, 20.0f, 2.0f, ":1", true));
        s.push_back(ParamSpec::floating(p + "dyn.att", base + 12, nm + "Dyn Attack", 0.1f, 200.0f, 10.0f, "ms", true));
        s.push_back(ParamSpec::floating(p + "dyn.rel", base + 13, nm + "Dyn Release", 5.0f, 2000.0f, 150.0f, "ms", true));
        s.push_back(ParamSpec::choice(p + "dyn.src", base + 14, nm + "Dyn Source", { "Internal", "External Sidechain" }, 0));
    }
    return s;
}

NightrigEq::NightrigEq() : params_(makeSpecs()) {
    idxOutGain = params_.indexOf("out.gain");
    idxPhase = params_.indexOf("eq.phase");
    idxQuality = params_.indexOf("quality");
    idxBypass = params_.indexOf("bypass");
    idxDelta = params_.indexOf("delta");
    idxMatch = params_.indexOf("match");
    idxAnalyser = params_.indexOf("analyser");
    for (int b = 0; b < kNumBands; ++b) {
        const std::string p = "b" + std::to_string(b + 1) + ".";
        auto& i = bandIdx_[static_cast<size_t>(b)];
        i.on = params_.indexOf(p + "on"); i.type = params_.indexOf(p + "type"); i.freq = params_.indexOf(p + "freq");
        i.gain = params_.indexOf(p + "gain"); i.q = params_.indexOf(p + "q"); i.slope = params_.indexOf(p + "slope");
        i.place = params_.indexOf(p + "place"); i.dyn = params_.indexOf(p + "dyn"); i.thr = params_.indexOf(p + "dyn.thr");
        i.range = params_.indexOf(p + "dyn.range"); i.ratio = params_.indexOf(p + "dyn.ratio");
        i.att = params_.indexOf(p + "dyn.att"); i.rel = params_.indexOf(p + "dyn.rel"); i.src = params_.indexOf(p + "dyn.src");
    }
    for (auto& a : uiDynDb_) a.store(0.0f);
}

// ---------------------------------------------------------------------------
void NightrigEq::prepare(double sampleRate, int maxBlockSize, int numChannels) {
    sr_ = sampleRate;
    maxBlock_ = std::max(1, maxBlockSize);
    channels_ = std::clamp(numChannels, 1, kMaxChannels);

    for (auto& band : bands_) {
        band.freq.prepare(sr_, 0.030); band.q.prepare(sr_, 0.030);
        band.gain.prepare(sr_, 0.030); band.mix.prepare(sr_, 0.015);
        band.env.prepare(sr_);
    }
    outGain_.prepare(sr_, 0.030);
    switchFade_.prepare(sr_, 0.010);
    const int maxLatency = kLinearBlock + kMaxKernel / 2;
    output_.prepare(sr_, maxBlock_, channels_, maxLatency);
    analyser_.prepare(sr_, 4096);
    scratch_.assign(static_cast<size_t>(maxBlock_), 0.0f);
    detect_.assign(static_cast<size_t>(maxBlock_), 0.0f);

    for (auto& bank : convs_) for (auto& c : bank) c.prepare(kLinearBlock, kMaxKernel);
    for (auto& set : slots_) for (auto& s : set) convs_[0][0].allocateSlot(s);
    for (auto& b : xbuf_) b.assign(static_cast<size_t>(maxBlock_), 0.0f);
    xfadeLen_ = std::max(1, static_cast<int>(std::lround(0.010 * sr_))); // 10 ms latency crossfade
    cur_ = 0; xstate_ = LengthXfade::Idle; warmSet_ = -1;
    designFft_[0].prepare(2048); designFft_[1].prepare(4096); designFft_[2].prepare(8192);
    designBuf_.assign(kMaxKernel, {});
    designKernel_.assign(kMaxKernel, 0.0f);
    pendingSet_ = -1; activeSet_ = -1; prevSet_ = -1;
    designedCounter_ = kNothingDesigned;

    updateNonRealtime();      // have a linear-phase kernel ready before audio starts
    consumeKernelAndSwitch(); // hand it to the convolvers
    reset();                  // sync smoothers/phase/latency with the current parameters
}

void NightrigEq::reset() noexcept {
    for (int b = 0; b < kNumBands; ++b) {
        auto& band = bands_[static_cast<size_t>(b)];
        const auto& i = bandIdx_[static_cast<size_t>(b)];
        band.freq.setImmediate(params_.get(i.freq));
        band.q.setImmediate(params_.get(i.q));
        band.gain.setImmediate(params_.get(i.gain));
        band.type = static_cast<FilterType>(params_.getInt(i.type));
        band.slope = params_.getInt(i.slope);
        band.place = static_cast<Placement>(params_.getInt(i.place));
        band.mix.setImmediate(params_.getBool(i.on) ? 1.0f : 0.0f);
        for (auto& ch : band.filters) for (auto& f : ch) f.reset();
        band.detector.reset();
        band.env.reset();
        band.dynDb = 0.0f;
    }
    outGain_.setImmediate(dbToGain(params_.get(idxOutGain)));
    if (xstate_ != LengthXfade::Idle) abortLengthTransition();
    for (auto& bank : convs_) for (auto& c : bank) c.reset();
    output_.reset();
    output_.snapTo(params_.getBool(idxBypass), params_.getBool(idxDelta));
    activePhase_ = static_cast<Phase>(params_.getInt(idxPhase));
    activePhaseAtomic_ = static_cast<int>(activePhase_);
    switchFade_.setImmediate(1.0f);
    const auto* k = conv(0).kernel();
    const int lat = (activePhase_ == Phase::Linear && k) ? kLinearBlock + k->kernelLength / 2 : 0;
    output_.setLatency(lat);
    latency_ = lat;
}

double NightrigEq::tailSeconds() const noexcept {
    return activePhase_ == Phase::Linear ? static_cast<double>(kMaxKernel) / sr_ : 0.05;
}

bool NightrigEq::bandAffects(Placement p, int channel, int nch) const noexcept {
    if (nch < 2) return p != Placement::Side; // mono: side bands have nothing to act on
    if (p == Placement::Stereo) return true;
    return (p == Placement::Mid) ? channel == 0 : channel == 1;
}

NightrigEq::BandDesign NightrigEq::designBand(int, float freq, float gainDb, float q, FilterType type, int slope) const noexcept {
    BandDesign d{};
    d.type = type;
    const bool cut = type == FilterType::LowCut || type == FilterType::HighCut;
    d.stages = cut ? std::clamp(slope + 1, 1, kMaxStages) : 1;
    for (int s = 0; s < d.stages; ++s) {
        const double qs = (cut && d.stages > 1) ? butterworthQ(d.stages, s) : static_cast<double>(q);
        d.c[static_cast<size_t>(s)] = designBiquad(type, freq, qs, gainDb, sr_);
    }
    return d;
}

NightrigEq::BandDesign NightrigEq::designBandFromParams(int b) const noexcept {
    const auto& i = bandIdx_[static_cast<size_t>(b)];
    auto d = designBand(b, params_.get(i.freq), params_.get(i.gain), params_.get(i.q),
                        static_cast<FilterType>(params_.getInt(i.type)), params_.getInt(i.slope));
    d.place = static_cast<Placement>(params_.getInt(i.place));
    return d;
}

double NightrigEq::responseDb(double freqHz, int channel) const {
    double mag = 1.0;
    for (int b = 0; b < kNumBands; ++b) {
        const auto& i = bandIdx_[static_cast<size_t>(b)];
        if (!params_.getBool(i.on)) continue;
        const auto d = designBandFromParams(b);
        if (!bandAffects(d.place, channel, 2)) continue;
        for (int s = 0; s < d.stages; ++s) mag *= d.c[static_cast<size_t>(s)].magnitude(freqHz, sr_);
    }
    return 20.0 * std::log10(std::max(mag, 1e-12)) + params_.get(idxOutGain);
}

// ---------------------------------------------------------------------------
// Linear-phase kernel design (non-RT; no allocation after prepare()).
// Zero-phase frequency sampling of the summed static band response,
// centred at L/2 and Blackman-windowed -> exact group delay of L/2.
// ---------------------------------------------------------------------------
void NightrigEq::designKernel(int channel, int length, KernelSpectra& slot) {
    std::array<BandDesign, kNumBands> designs{};
    std::array<bool, kNumBands> active{};
    for (int b = 0; b < kNumBands; ++b) {
        const auto& i = bandIdx_[static_cast<size_t>(b)];
        designs[static_cast<size_t>(b)] = designBandFromParams(b);
        active[static_cast<size_t>(b)] = params_.getBool(i.on)
            && bandAffects(designs[static_cast<size_t>(b)].place, channel, channels_);
    }
    const int half = length / 2;
    auto* buf = designBuf_.data();
    for (int k = 0; k <= half; ++k) {
        const double f = static_cast<double>(k) * sr_ / length;
        double mag = 1.0;
        for (int b = 0; b < kNumBands; ++b) {
            if (!active[static_cast<size_t>(b)]) continue;
            const auto& d = designs[static_cast<size_t>(b)];
            for (int s = 0; s < d.stages; ++s) mag *= d.c[static_cast<size_t>(s)].magnitude(std::max(f, 0.001), sr_);
        }
        buf[k] = { static_cast<float>(mag), 0.0f };
        if (k > 0 && k < half) buf[length - k] = buf[k];
    }
    designFft_[static_cast<size_t>(lengthIndex(length))].inverse(buf);
    const float norm = 1.0f / static_cast<float>(length);
    for (int n = 0; n < length; ++n) {
        const int src = (n - half + length) % length;
        const double w = 0.42 - 0.5 * std::cos(kTwoPi * n / length) + 0.08 * std::cos(2.0 * kTwoPi * n / length);
        designKernel_[static_cast<size_t>(n)] = buf[src].real() * norm * static_cast<float>(w);
    }
    convs_[0][0].computeSpectra(designKernel_.data(), length, slot); // const: no audio-thread state touched
}

bool NightrigEq::updateNonRealtime() {
    if (pendingSet_.load(std::memory_order_acquire) != -1) return false; // audio has not consumed the last one
    const uint32_t counter = params_.changeCounter();
    if (counter == designedCounter_) return false;
    // Warm first: the audio thread moves it to active and then clears it, so a cleared value means active is already the new one.
    const int warm = warmSet_.load(std::memory_order_acquire);
    const int active = activeSet_.load(std::memory_order_acquire), prev = prevSet_.load(std::memory_order_acquire);
    int freeSet = 0;
    while (freeSet == active || freeSet == prev || freeSet == warm) ++freeSet;
    const int len = linearKernelLength(static_cast<QualityMode>(params_.getInt(idxQuality)));
    for (int c = 0; c < channels_; ++c) designKernel(c, len, slots_[static_cast<size_t>(freeSet)][static_cast<size_t>(c)]);
    designedCounter_ = counter;
    pendingSet_.store(freeSet, std::memory_order_release);
    return true;
}

// RT: take a freshly designed kernel and run the click-free mode-switch state machine.
//
// Quality change in linear phase (NR-H1, NR-01): the new kernel has another
// length, hence another latency. It is loaded into the spare convolver bank
// and runs in parallel until its output is fully valid (kernel length + one
// partition). Then the wet path (old bank -> new bank) and the dry path (old
// delay tap -> new delay tap) crossfade over the same 10 ms with the same
// per-sample gain, and the reported latency switches at the start of that
// crossfade. Audio never drops out and bypass/delta stay continuous.
//
// Minimum <-> linear switches keep the fade-out / switch / fade-in path.
void NightrigEq::installKernel(int set, bool crossfade) noexcept {
    for (int c = 0; c < channels_; ++c) conv(c).setKernel(&slots_[static_cast<size_t>(set)][static_cast<size_t>(c)], crossfade);
    prevSet_.store(crossfade ? activeSet_.load() : -1, std::memory_order_release);
    activeSet_.store(set, std::memory_order_release);
    pendingSet_.store(-1, std::memory_order_release);
}

void NightrigEq::startLengthTransition(int set) noexcept {
    auto& bank = convs_[static_cast<size_t>(1 - cur_)];
    for (int c = 0; c < channels_; ++c) {
        bank[static_cast<size_t>(c)].reset();
        bank[static_cast<size_t>(c)].setKernel(&slots_[static_cast<size_t>(set)][static_cast<size_t>(c)], false);
    }
    warmLen_ = slots_[static_cast<size_t>(set)][0].kernelLength;
    warmed_ = 0;
    xfadePos_ = 0;
    xstate_ = LengthXfade::Warming;
    warmSet_.store(set, std::memory_order_release);
    pendingSet_.store(-1, std::memory_order_release);
}

void NightrigEq::abortLengthTransition() noexcept {
    xstate_ = LengthXfade::Idle;
    warmSet_.store(-1, std::memory_order_release);
    // The dropped kernel was the only one of the wanted length: have it designed again (NR2-03).
    designedCounter_.store(kNothingDesigned, std::memory_order_release);
}

void NightrigEq::finishLengthTransition() noexcept {
    cur_ = 1 - cur_;
    xstate_ = LengthXfade::Idle;
    prevSet_.store(-1, std::memory_order_release);
    activeSet_.store(warmSet_.load(std::memory_order_relaxed), std::memory_order_release);
    warmSet_.store(-1, std::memory_order_release);
}

void NightrigEq::consumeKernelAndSwitch() noexcept {
    if (prevSet_.load(std::memory_order_relaxed) != -1 && !conv(0).isCrossfading())
        prevSet_.store(-1, std::memory_order_release);

    const auto desired = static_cast<Phase>(params_.getInt(idxPhase));
    const int desiredLen = linearKernelLength(static_cast<QualityMode>(params_.getInt(idxQuality)));

    if (xstate_ == LengthXfade::Fading) return; // short; finishes in processChunk, then pending is handled
    if (xstate_ == LengthXfade::Warming) {
        if (desired != Phase::Linear || desiredLen != warmLen_) {
            abortLengthTransition(); // phase or quality changed again: drop the warming kernel
        } else {
            // A band edit designed meanwhile stays pending; it is crossfaded in
            // on the new bank right after the transition (as any band edit).
            if (warmed_ < warmLen_ + 2 * kLinearBlock) return;
            // New bank is valid: crossfade wet and dry to the new latency together.
            xstate_ = LengthXfade::Fading;
            xfadePos_ = 0;
            const int lat = kLinearBlock + warmLen_ / 2;
            output_.setLatency(lat, xfadeLen_);
            latency_.store(lat, std::memory_order_release);
            return;
        }
    }

    const int pending = pendingSet_.load(std::memory_order_acquire);
    if (pending != -1) {
        const auto* cur = conv(0).kernel();
        const int newLen = slots_[static_cast<size_t>(pending)][0].kernelLength;
        const bool lengthChange = activePhase_ == Phase::Linear && cur && cur->kernelLength != newLen;
        if (!lengthChange)
            installKernel(pending, activePhase_ == Phase::Linear && cur != nullptr);
        else if (desired == Phase::Linear && newLen == desiredLen)
            startLengthTransition(pending);
        else if (desired == Phase::Linear)
            pendingSet_.store(-1, std::memory_order_release); // stale length (quality changed again): redesign
        // else: leaving linear phase - installed once silent in minimum phase
    }

    const auto* k = conv(0).kernel();
    const bool lengthMismatch = desired == Phase::Linear && (!k || k->kernelLength != desiredLen);
    const bool needSwitch = desired != activePhase_;

    if (!needSwitch) { switchFade_.setTarget(1.0f); return; }
    switchFade_.setTarget(0.0f);
    if (switchFade_.isSmoothing() || switchFade_.current() > 0.0f) return;
    // Silent now: switch.
    if (desired == Phase::Linear) {
        if (lengthMismatch) return; // wait for the right kernel (designed on the non-RT thread)
        for (int c = 0; c < channels_; ++c) conv(c).reset();
        activePhase_ = Phase::Linear;
        const int lat = kLinearBlock + k->kernelLength / 2;
        output_.setLatency(lat);
        latency_.store(lat, std::memory_order_release);
    } else {
        for (auto& band : bands_) for (auto& ch : band.filters) for (auto& f : ch) f.reset();
        activePhase_ = Phase::Minimum;
        output_.setLatency(0);
        latency_.store(0, std::memory_order_release);
        const int stale = pendingSet_.load(std::memory_order_acquire);
        if (stale != -1) installKernel(stale, false); // a kernel held back while fading out of linear phase
    }
    activePhaseAtomic_.store(static_cast<int>(activePhase_), std::memory_order_release);
    switchFade_.setTarget(1.0f);
}

// ---------------------------------------------------------------------------
void NightrigEq::process(ProcessContext& ctx) noexcept {
    ScopedNoDenormals noDenormals;
    const int nch = std::min(ctx.numChannels, channels_);
    if (nch <= 0 || ctx.numSamples <= 0 || maxBlock_ == 0) return;

    for (int done = 0; done < ctx.numSamples;) {
        const int n = std::min(maxBlock_, ctx.numSamples - done);
        std::array<float*, kMaxChannels> ch{};
        for (int c = 0; c < nch; ++c) ch[static_cast<size_t>(c)] = ctx.channels[c] + done;
        std::array<const float*, kMaxChannels> sc{};
        const int nsc = std::min(ctx.numSidechainChannels, kMaxChannels);
        for (int c = 0; c < nsc; ++c) sc[static_cast<size_t>(c)] = ctx.sidechain[c] + done;
        processChunk(ch.data(), nch, n, sc.data(), ctx.sidechain ? nsc : 0);
        done += n;
    }
}

void NightrigEq::processChunk(float* const* ch, int nch, int n, const float* const* sc, int nsc) noexcept {
    for (int c = 0; c < nch; ++c) sanitizeBuffer(ch[c], n);
    consumeKernelAndSwitch(); // before captureDry: a latency change applies to dry and wet in the same block
    output_.captureDry(ch, nch, n);

    const int analyserMode = params_.getInt(idxAnalyser);
    auto pushAnalyser = [&] {
        for (int i = 0; i < n; ++i) scratch_[static_cast<size_t>(i)] = nch == 2 ? 0.5f * (ch[0][i] + ch[1][i]) : ch[0][i];
        analyser_.push(scratch_.data(), n);
    };
    if (analyserMode == 1) pushAnalyser();

    // Encode L/R -> M/S (linear filters commute with the M/S matrix, so a
    // "Stereo" band applied to M and S equals applying it to L and R).
    if (nch == 2)
        for (int i = 0; i < n; ++i) { const float l = ch[0][i], r = ch[1][i]; ch[0][i] = 0.5f * (l + r); ch[1][i] = 0.5f * (l - r); }

    if (activePhase_ == Phase::Minimum) {
        const int interval = coefficientInterval(static_cast<QualityMode>(params_.getInt(idxQuality)));
        for (int start = 0; start < n; start += interval) {
            const int len = std::min(interval, n - start);
            std::array<float*, kMaxChannels> sub{};
            for (int c = 0; c < nch; ++c) sub[static_cast<size_t>(c)] = ch[c] + start;
            std::array<const float*, kMaxChannels> subSc{};
            for (int c = 0; c < nsc; ++c) subSc[static_cast<size_t>(c)] = sc[c] + start;
            for (int b = 0; b < kNumBands; ++b) processBand(b, sub.data(), nch, len, subSc.data(), nsc);
        }
    } else {
        if (xstate_ != LengthXfade::Idle) {
            auto& next = convs_[static_cast<size_t>(1 - cur_)];
            for (int c = 0; c < nch; ++c) next[static_cast<size_t>(c)].process(ch[c], xbuf_[static_cast<size_t>(c)].data(), n);
        }
        for (int c = 0; c < nch; ++c) conv(c).process(ch[c], ch[c], n);
        if (xstate_ == LengthXfade::Warming) {
            warmed_ += n;
        } else if (xstate_ == LengthXfade::Fading) {
            // Same gain law and start sample as OutputStage's dry crossfade.
            for (int c = 0; c < nch; ++c) {
                const float* nb = xbuf_[static_cast<size_t>(c)].data();
                for (int i = 0; i < n; ++i) {
                    const int k = xfadePos_ + i;
                    const float a = k < xfadeLen_ ? static_cast<float>(k + 1) / static_cast<float>(xfadeLen_) : 1.0f;
                    ch[c][i] += a * (nb[i] - ch[c][i]);
                }
            }
            xfadePos_ += n;
            if (xfadePos_ >= xfadeLen_) finishLengthTransition();
        }
        for (int b = 0; b < kNumBands; ++b) uiDynDb_[static_cast<size_t>(b)].store(0.0f, std::memory_order_relaxed);
    }

    if (nch == 2)
        for (int i = 0; i < n; ++i) { const float m = ch[0][i], s = ch[1][i]; ch[0][i] = m + s; ch[1][i] = m - s; }

    outGain_.setTarget(dbToGain(params_.get(idxOutGain)));
    for (int i = 0; i < n; ++i) {
        const float g = outGain_.next() * switchFade_.next();
        for (int c = 0; c < nch; ++c) ch[c][i] *= g;
    }

    output_.finish(ch, nch, n, params_.getBool(idxBypass), params_.getBool(idxDelta), params_.getBool(idxMatch));
    if (analyserMode == 2) pushAnalyser();
}

void NightrigEq::processBand(int b, float* const* ch, int nch, int n, const float* const* sc, int nsc) noexcept {
    auto& band = bands_[static_cast<size_t>(b)];
    const auto& i = bandIdx_[static_cast<size_t>(b)];

    const auto wantType = static_cast<FilterType>(params_.getInt(i.type));
    const int wantSlope = params_.getInt(i.slope);
    const auto wantPlace = static_cast<Placement>(params_.getInt(i.place));
    const bool on = params_.getBool(i.on);
    const bool structural = wantType != band.type || wantSlope != band.slope || wantPlace != band.place;

    if (structural) {
        // Fade the band out, switch topology while silent, then fade back in.
        if (band.mix.current() <= 0.0f && !band.mix.isSmoothing()) {
            band.type = wantType; band.slope = wantSlope; band.place = wantPlace;
            for (auto& c : band.filters) for (auto& f : c) f.reset();
            band.mix.setTarget(on ? 1.0f : 0.0f);
        } else {
            band.mix.setTarget(0.0f);
        }
    } else {
        if (on && band.mix.current() <= 0.0f && !band.mix.isSmoothing())
            for (auto& c : band.filters) for (auto& f : c) f.reset(); // re-enable from clean state
        band.mix.setTarget(on ? 1.0f : 0.0f);
    }

    band.freq.setTarget(params_.get(i.freq));
    band.q.setTarget(params_.get(i.q));
    band.gain.setTarget(params_.get(i.gain));
    const float freq = band.freq.skip(n), q = band.q.skip(n), gain = band.gain.skip(n);

    if (band.mix.current() <= 0.0f && !band.mix.isSmoothing()) {
        band.dynDb = 0.0f;
        uiDynDb_[static_cast<size_t>(b)].store(0.0f, std::memory_order_relaxed);
        return;
    }

    // Dynamic EQ: detector = band-pass at the band frequency on the chosen source.
    float dyn = 0.0f;
    if (params_.getBool(i.dyn) && isGainType(band.type)) {
        band.detector.setCoeffs(designBiquad(FilterType::BandPass, freq, std::max(0.3f, q), 0.0, sr_));
        band.env.setTimes(params_.get(i.att), params_.get(i.rel));
        const bool external = params_.getInt(i.src) == static_cast<int>(DetectorSource::External) && nsc > 0;
        for (int s = 0; s < n; ++s) {
            float x;
            if (external) { x = 0.0f; for (int c = 0; c < nsc; ++c) x += sc[c][s]; x /= static_cast<float>(nsc); }
            else if (nch == 2) {
                // M/S domain: reconstruct the band's own signal.
                x = band.place == Placement::Mid ? ch[0][s]
                  : band.place == Placement::Side ? ch[1][s]
                  : std::max(std::fabs(ch[0][s] + ch[1][s]), std::fabs(ch[0][s] - ch[1][s]));
            } else x = ch[0][s];
            band.env.process(band.detector.process(x));
        }
        const float over = band.env.levelDb() - params_.get(i.thr);
        if (over > 0.0f) {
            const float range = params_.get(i.range);
            const float amount = std::min(std::fabs(range), over * (1.0f - 1.0f / params_.get(i.ratio)));
            dyn = range < 0.0f ? -amount : amount;
        }
    } else {
        band.env.reset();
    }
    band.dynDb = dyn;
    uiDynDb_[static_cast<size_t>(b)].store(dyn, std::memory_order_relaxed);

    const auto d = designBand(b, freq, gain + dyn, q, band.type, band.slope);
    for (int c = 0; c < nch; ++c)
        for (int s = 0; s < d.stages; ++s)
            band.filters[static_cast<size_t>(c)][static_cast<size_t>(s)].setCoeffs(d.c[static_cast<size_t>(s)]);

    const bool affects[kMaxChannels] = { bandAffects(band.place, 0, nch), bandAffects(band.place, 1, nch) };
    for (int s = 0; s < n; ++s) {
        const float m = band.mix.next();
        for (int c = 0; c < nch; ++c) {
            if (!affects[c]) continue;
            float y = ch[c][s];
            for (int st = 0; st < d.stages; ++st) y = band.filters[static_cast<size_t>(c)][static_cast<size_t>(st)].process(y);
            ch[c][s] += m * (y - ch[c][s]);
        }
    }
}

} // namespace nightrig::eq

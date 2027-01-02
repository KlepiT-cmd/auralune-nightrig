#include "nightrig/amp/HeadEngine.h"
#include "nightrig/core/Platform.h"
#include <algorithm>
#include <cmath>

namespace nightrig::amp {

double HeadEngine::audioTaper(double x) noexcept {
    return (std::pow(81.0, std::clamp(x, 0.0, 1.0)) - 1.0) / 80.0;
}

void HeadEngine::OnePole::setFrequency(double hz, double fs) noexcept {
    a = 1.0 - std::exp(-kTwoPi * std::min(hz, 0.45 * fs) / fs);
}

void HeadEngine::Filter::set(FilterType t, double hz, double q, double db, double fs) noexcept {
    active = std::fabs(db) > 0.01;
    c = active ? designBiquad(t, hz, q, db, fs) : BiquadCoeffs::identity();
}

void HeadEngine::Filter::setAlways(FilterType t, double hz, double q, double db, double fs) noexcept {
    active = true;
    c = designBiquad(t, hz, q, db, fs);
}

void HeadEngine::Stage::reset() noexcept {
    divider.reset(); cathode.reset(); clip.reset(); coupling.z = 0.0; gridCharge = 0.0;
}

void HeadEngine::prepare(double sampleRate, int maxBlock, int oversampling) {
    baseRate_ = sampleRate;
    os_.prepare(maxBlock);
    setOversampling(oversampling);
}

void HeadEngine::setOversampling(int factor) noexcept {
    os_.setFactor(factor);
    fs_ = baseRate_ * os_.factor();
    drive_.setSampleRate(fs_);
    driveBlend_.prepare(fs_, 0.030);
    configure();
    reset();
}

void HeadEngine::select(int head, int mode) noexcept {
    head_ = std::clamp(head, 0, numHeads_ - 1);
    mode_ = std::clamp(mode, 0, model().numModes() - 1);
    configure();
    reset();
}

void HeadEngine::reset() noexcept {
    os_.reset();
    for (auto& s : stages_) s.reset();
    parallel_.reset(); tone_.reset();
    cut_.z = transformerLow_.z = transformerHigh_.z = 0.0;
    presence_.reset(); depth_.reset(); speakerBump_.reset(); speakerRise_.reset();
    driver_.reset(); pushA_.reset(); pushB_.reset(); notch_.reset();
    for (auto& b : bands_) b.reset();
    for (auto& b : deepBands_) b.reset();
    brightBand_.reset();
    driveLow1_.z = driveLow2_.z = 0.0;
    snapDrive_ = true;
    gridCharge_ = supply_ = 0.0;
    snapMaster_ = true;
}

void HeadEngine::configure() noexcept {
    const auto& m = modeModel();
    const auto& p = model().power;
    for (size_t i = 0; i < m.triodes.size(); ++i) {
        const auto& t = m.triodes[i];
        auto& s = stages_[i];
        s.hasDivider = t.in.source > 0.0;
        s.coupling.setFrequency(t.coupling, fs_);
        s.idle = t.solid ? 0.0 : -0.2 * t.cutoff;
        s.idleOut = AntialiasedClipper::shape(s.idle, t.gridLimit, t.cutoff);
        s.cathode.set(FilterType::LowShelf, std::max(20.0, t.cathodeHz), 0.6, t.cathodeDb, fs_);
    }
    auto rate = [this](double seconds) { return 1.0 - std::exp(-1.0 / (seconds * fs_)); };
    chargeRate_ = rate(0.0022);    // 22 nF through the driving plate and grid stopper
    releaseRate_ = rate(0.022);    // 22 nF through the grid leak
    sagAttack_ = rate(0.012);
    sagRelease_ = rate(0.110);
    transformerLow_.setFrequency(p.transformerLow, fs_);
    transformerHigh_.setFrequency(p.transformerHigh, fs_);
    // Without feedback the output impedance is high, so the speaker's own
    // impedance curve (bass resonance, inductive rise) shapes the response.
    const double looseness = std::clamp(1.0 - p.feedbackDb / 12.0, 0.0, 1.0);
    speakerBump_.set(FilterType::Bell, 100.0, 1.2, 5.0 * looseness, fs_);
    speakerRise_.set(FilterType::HighShelf, 3000.0, 0.6, 4.0 * looseness, fs_);
    dirty_ = true;
}

void HeadEngine::buildDivider(RcNetwork& net, const Divider& d, double position, double bright) noexcept {
    enum { In = RcNetwork::kInput, Top, Wiper };
    const double pos = std::clamp(position, 1e-5, 1.0 - 1e-5);
    net.clear();
    net.resistor(In, Top, d.source);
    net.resistor(Top, Wiper, d.pot * (1.0 - pos));
    net.resistor(Wiper, 0, d.pot * pos);
    net.capacitor(Wiper, 0, d.loadCap);
    // A switched-off bright capacitor shrinks to stray capacitance instead of leaving
    // the netlist, so its voltage always follows the pot.
    if (d.brightCap > 0.0) net.capacitor(Top, Wiper, d.brightSwitched ? std::max(0.5e-12, d.brightCap * bright) : d.brightCap);
    net.build(Wiper, fs_);
}

void HeadEngine::buildTweed(RcNetwork& net, double volume, double tone) noexcept {
    // One tone pot between a treble bypass (500 pF from the top of the volume)
    // and a treble bleed (4.7 nF to ground), its wiper on the volume wiper.
    enum { In = RcNetwork::kInput, Top, Wiper, Bypass, Bleed };
    const double v = std::clamp(volume, 1e-5, 1.0 - 1e-5), t = std::clamp(tone, 1e-4, 1.0 - 1e-4);
    net.clear();
    net.resistor(In, Top, 40e3);
    net.resistor(Top, Wiper, 1e6 * (1.0 - v));
    net.resistor(Wiper, 0, 1e6 * v);
    net.resistor(Bypass, Wiper, 1e6 * (1.0 - t));
    net.resistor(Wiper, Bleed, 1e6 * t);
    net.capacitor(Top, Bypass, 500e-12);
    net.capacitor(Bleed, 0, 4.7e-9);
    net.capacitor(Wiper, 0, 120e-12);
    net.build(Wiper, fs_);
}

void HeadEngine::buildToneStack(const Panel& p) noexcept {
    const auto& t = model().tone;
    if (t.treblePot <= 0.0) return;
    enum { In = RcNetwork::kInput, Drive, TrebleTop, Out, TrebleBottom, MidTop, Slope, MidWiper };
    const double treble = p.knobs[Treble] * 0.1, bass = audioTaper(p.knobs[Bass] * 0.1), mid = p.knobs[Mid] * 0.1;
    tone_.clear();
    tone_.resistor(In, Drive, t.source);
    tone_.capacitor(Drive, TrebleTop, t.trebleCap);
    tone_.resistor(Drive, Slope, t.slope);
    tone_.resistor(TrebleTop, Out, t.treblePot * (1.0 - treble));
    tone_.resistor(Out, TrebleBottom, t.treblePot * treble);
    tone_.capacitor(Slope, TrebleBottom, t.bassCap);
    tone_.resistor(TrebleBottom, MidTop, t.bassPot * bass);
    if (t.midPot > 0.0) {
        tone_.resistor(MidTop, MidWiper, t.midPot * (1.0 - mid));
        tone_.capacitor(Slope, MidWiper, t.midCap);
        tone_.resistor(MidWiper, 0, t.midPot * mid);
    } else {
        tone_.capacitor(Slope, MidTop, t.midCap);
        tone_.resistor(MidTop, 0, t.midFixed);
    }
    tone_.resistor(Out, 0, 1e6);
    tone_.build(Out, fs_);
}

void HeadEngine::updatePanel(const Panel& p) noexcept {
    if (!dirty_ && p.knobs == last_.knobs && !(p.bright < last_.bright) && !(p.bright > last_.bright)) return;
    dirty_ = false;
    last_ = p;
    const auto& h = model();
    const auto& m = modeModel();
    for (size_t i = 0; i < m.triodes.size(); ++i) {
        const auto& d = m.triodes[i].in;
        if (d.source <= 0.0) continue;
        const double pos = d.knob >= 0 ? audioTaper(p.knobs[static_cast<size_t>(d.knob)] * 0.1) : d.fixed;
        if (m.tweedTone && d.knob == Gain) buildTweed(stages_[i].divider, pos, p.knobs[Treble] * 0.1);
        else buildDivider(stages_[i].divider, d, pos, p.bright);
        if (m.jumpered && d.knob == Gain) {
            const double pos2 = audioTaper(p.knobs[Gain2] * 0.1);
            if (m.tweedTone) buildTweed(parallel_, pos2, std::min(0.5, p.knobs[Treble] * 0.1)); // no treble bypass on this side
            else buildDivider(parallel_, { Gain2, d.source, d.pot, 1.0, 0.0, d.loadCap, false }, pos2, 0.0);
        }
    }
    buildToneStack(p);
    for (size_t i = 0; i < bands_.size(); ++i) {
        const auto& b = h.bands[i];
        if (b.knob < 0) { bands_[i].active = false; continue; }
        const double x = p.knobs[static_cast<size_t>(b.knob)] * 0.2 - 1.0;
        const double hz = b.sweepKnob < 0 ? b.hz : b.hz * std::pow(b.sweepHz / b.hz, p.knobs[static_cast<size_t>(b.sweepKnob)] * 0.1);
        bands_[i].setAlways(b.type, hz, b.q, x * (x > 0.0 ? b.boostDb : b.cutDb), fs_);
    }
    const auto add = [this](Filter& f, const SwitchBand& b) {
        if (std::fabs(b.db) > 0.0) f.setAlways(b.type, b.hz, b.q, b.db, fs_); else f.active = false;
    };
    add(brightBand_, h.brightBand);
    for (size_t i = 0; i < deepBands_.size(); ++i) add(deepBands_[i], h.deepBands[i]);
    blend_ = p.knobs[Gain2] * 0.1;

    const auto& pw = h.power;
    masterGain_ = m.makeup * (h.labels[Master] ? audioTaper(p.knobs[Master] * 0.1) : 1.0);
    // The feedback loop lowers gain everywhere; presence and depth take the
    // feedback away again at the top and the bottom.
    masterGain_ *= dbToGain(-pw.feedbackDb);
    presence_.set(FilterType::HighShelf, pw.presenceHz, 0.6, h.labels[Presence] ? pw.feedbackDb * p.knobs[Presence] * 0.1 : 0.0, fs_);
    depth_.set(FilterType::LowShelf, pw.depthHz, 0.8, h.labels[Depth] ? pw.feedbackDb * p.knobs[Depth] * 0.1 : 0.0, fs_);
    // Cut: 4.7 nF and a 250k pot across the phase inverter outputs.
    cut_.setFrequency(h.labels[Cut] && h.cutIsLowpass ? 16000.0 * std::pow(0.09, p.knobs[Cut] * 0.1) : 0.45 * fs_, fs_);
}

inline double HeadEngine::tube(Stage& s, const Triode& t, double grid) noexcept {
    if (t.solid) return s.coupling.high(-t.gain * s.clip.process(s.cathode.process(grid), t.gridLimit, t.cutoff));
    // Grid current charges the coupling capacitor on loud peaks; the bias then
    // drifts towards cutoff and recovers slowly (compression, "bloom").
    const double g = s.cathode.process(grid) - s.gridCharge;
    const double over = g - 0.8 * t.gridLimit;
    s.gridCharge += over > 0.0 ? chargeRate_ * over : -releaseRate_ * s.gridCharge;
    return s.coupling.high(-t.gain * (s.clip.process(g + s.idle, t.gridLimit, t.cutoff) - s.idleOut));
}

void HeadEngine::resetDrive(const DriveSettings& d) noexcept {
    drive_.reset(d.on, d.type);
    driveLow1_.z = driveLow2_.z = 0.0;
    snapDrive_ = true;
}

// lows + pedal(x - lows): with the pedal transparent the sum is x again, so nothing is lost at the crossover.
void HeadEngine::processDrive(double* x, int n, const DriveSettings& d) noexcept {
    driveBlend_.setTarget(static_cast<float>(d.blend));
    const double lowsTarget = d.cleanBelow > 0.0 ? 1.0 : 0.0;
    if (snapDrive_) { driveBlend_.setImmediate(driveBlend_.target()); driveLows_ = lowsTarget; }
    if (d.cleanBelow > 0.0) { driveLow1_.a = driveLow2_.a = 1.0 - std::exp(-kTwoPi * d.cleanBelow / fs_); }
    const bool plain = driveLows_ <= 0.0 && lowsTarget <= 0.0 && !driveBlend_.isSmoothing() && driveBlend_.current() >= 1.0f;
    snapDrive_ = false;
    if (plain) { drive_.process(x, n, d.on, d.type, d.drive, d.tone, d.level); return; }
    constexpr int kPart = 64;
    std::array<double, kPart> dry, low;
    const double step = std::clamp(lowsTarget - driveLows_, -1.0, 1.0) * std::min(1.0, n / (0.020 * fs_)) / n;
    for (int start = 0; start < n; start += kPart) {
        const int len = std::min(kPart, n - start);
        double* v = x + start;
        for (int i = 0; i < len; ++i) {
            const auto k = static_cast<size_t>(i);
            driveLows_ = std::clamp(driveLows_ + step, 0.0, 1.0);
            dry[k] = v[i];
            low[k] = driveLows_ * driveLow2_.low(driveLow1_.low(v[i]));
            v[i] -= low[k];
        }
        drive_.process(v, len, d.on, d.type, d.drive, d.tone, d.level);
        for (int i = 0; i < len; ++i) {
            const auto k = static_cast<size_t>(i);
            v[i] = dry[k] + driveBlend_.next() * (v[i] + low[k] - dry[k]);
        }
    }
    if (std::fabs(lowsTarget - driveLows_) < 1e-3) driveLows_ = lowsTarget;
}

void HeadEngine::process(const double* in, double* out, int n, const Panel& panel, const DriveSettings& drive) noexcept {
    updatePanel(panel);
    const auto& m = modeModel();
    const auto& pw = model().power;
    const bool hasTone = model().tone.treblePot > 0.0;
    int count = 0;
    while (count < kMaxTriodes && m.triodes[static_cast<size_t>(count)].gain > 0.0) ++count;

    const double bias = pw.tubeBias;
    const double overlap = std::clamp(pw.classA + (panel.bias - 0.5) * 0.6, 0.05, 1.0);
    const double notchDepth = std::clamp(pw.crossover + (0.5 - panel.bias) * 0.2, 0.0, 0.3);
    const double conduct = 1.15, cutoff = 0.25 + 0.9 * overlap; // in units of the bias voltage
    const double sagDepth = pw.sag * 2.0 * panel.sag;

    double* x = os_.upsample(in, n);
    const int total = n * os_.factor();
    for (int i = 0; i < total; ++i) x[i] *= kInputVolts;
    processDrive(x, total, drive);
    if (snapMaster_) { masterNow_ = masterGain_; blendNow_ = blend_; brightNow_ = panel.bright; deepNow_ = panel.deep; snapMaster_ = false; }
    const double brightStep = (panel.bright - brightNow_) / total, deepStep = (panel.deep - deepNow_) / total;
    // The switch filters always run; the switch fades between their input and output.
    const auto fade = [](Filter& f, double v, double amount) { return f.active ? v + amount * (f.process(v) - v) : v; };
    const double masterStep = (masterGain_ - masterNow_) / total, blendStep = (blend_ - blendNow_) / total;
    const auto& h = model();
    const bool hasBands = h.bands[0].knob >= 0;
    for (int i = 0; i < total; ++i) {
        double v = x[i], tap = 0.0;
        blendNow_ += blendStep;
        brightNow_ += brightStep;
        deepNow_ += deepStep;
        for (int s = 0; s < count; ++s) {
            auto& st = stages_[static_cast<size_t>(s)];
            const auto& t = m.triodes[static_cast<size_t>(s)];
            if (h.brightBand.before == s) v = fade(brightBand_, v, brightNow_);
            for (size_t b = 0; b < deepBands_.size(); ++b) if (h.deepBands[b].before == s) v = fade(deepBands_[b], v, deepNow_);
            double grid = st.hasDivider ? st.divider.process(v) : v;
            // Jumpered: both volumes see the first stage, 470k mixing resistors halve the sum.
            if (m.jumpered && s == 1) grid = 0.5 * (grid + parallel_.process(v));
            v = tube(st, t, grid);
            if (s == m.blendFrom) tap = v;
            if (s == m.blendTo) v = blendNow_ * v + (1.0 - blendNow_) * m.blendGain * tap;
            if (hasTone && s == m.toneAfter) v = tone_.process(v);
            if (hasBands && s == m.toneAfter) {
                for (auto& b : bands_) v = b.process(v);
                if (h.brightBand.before < 0) v = fade(brightBand_, v, brightNow_);
                for (size_t b = 0; b < deepBands_.size(); ++b) if (h.deepBands[b].before < 0) v = fade(deepBands_[b], v, deepNow_);
            }
        }
        v = depth_.process(presence_.process(v * (masterNow_ += masterStep)));
        v = cut_.low(driver_.process(v * pw.driverGain, pw.driverLimit, pw.driverLimit));

        // Push-pull pair: each tube runs into grid current one way and cutoff the other.
        if (pw.solid) {
            x[i] = transformerHigh_.low(transformerLow_.high(pushA_.process(v / bias, 1.0, 1.0)));
            continue;
        }
        const double supply = 1.0 - sagDepth * supply_;
        const double u = v / (bias * supply);
        // Overdriven grids push the bias colder for a moment: more crossover notch.
        const double hot = std::fabs(u) - 1.0;
        gridCharge_ += hot > 0.0 ? chargeRate_ * hot : -releaseRate_ * gridCharge_;
        double y = 0.5 * (pushA_.process(u, conduct, cutoff) - pushB_.process(-u, conduct, cutoff));
        y -= std::min(0.3, notchDepth + 0.25 * gridCharge_) * notch_.process(u, 0.12, 0.12);
        y *= supply;
        const double load = std::min(1.0, std::fabs(y));
        supply_ += (load > supply_ ? sagAttack_ : sagRelease_) * (load - supply_);

        y = transformerHigh_.low(transformerLow_.high(y));
        x[i] = speakerRise_.process(speakerBump_.process(y));
    }
    masterNow_ = masterGain_;
    blendNow_ = blend_;
    brightNow_ = panel.bright;
    deepNow_ = panel.deep;
    os_.downsample(out, n);
}

} // namespace nightrig::amp

// The pedalboard: the pedals on their own and inside Nightrig Amp.
#include "TestFramework.h"
#include "TestUtil.h"
#include "GoldenUtil.h"
#include "nightrig/amp/NightrigAmp.h"
#include "nightrig/core/FFT.h"
#include "nightrig/core/Oversampler.h"

#include <complex>
#include <limits>

using namespace nightrig;
using namespace nrtest;
using amp::NightrigAmp;
using namespace nightrig::pedals;

static constexpr double kFs = 48000.0;
static const char* const kSwitches[] = { "comp.on", "wah.on", "drive.on", "mod.on", "delay.on", "reverb.on" };

/** Decaying notes with a few harmonics, peak about -10 dBFS. */
static std::vector<double> notes(double seconds) {
    std::vector<double> x(static_cast<size_t>(kFs * seconds));
    const double f[] = { 110.0, 146.83, 196.0, 82.41 };
    for (size_t i = 0; i < x.size(); ++i) {
        const double t = std::fmod(static_cast<double>(i) / kFs, 0.5), w = kTwoPi * f[i / 24000 % 4] * t;
        x[i] = 0.2 * std::exp(-3.0 * t) * std::min(1.0, 400.0 * t) * std::min(1.0, 200.0 * (0.5 - t))
             * (std::sin(w) + 0.5 * std::sin(2 * w) + 0.25 * std::sin(3 * w) + 0.12 * std::sin(5 * w));
    }
    return x;
}

static std::vector<double> drive(std::vector<double> x, int type, double amount, double level = 5.0, int factor = 8) {
    Oversampler o; o.prepare(32); o.setFactor(factor);
    DrivePedal d; d.setSampleRate(kFs * factor); d.reset(true, type);
    for (size_t i = 0; i + 32 <= x.size(); i += 32) {
        double* v = o.upsample(&x[i], 32);
        for (int k = 0; k < 32 * factor; ++k) v[k] *= 1.5;
        d.process(v, 32 * factor, true, type, amount, 5.0, level);
        for (int k = 0; k < 32 * factor; ++k) v[k] /= 1.5;
        o.downsample(&x[i], 32);
    }
    return x;
}
static double level(const std::vector<double>& x) { double s = 0.0; for (double v : x) s += v * v; return 10.0 * std::log10(s / static_cast<double>(x.size()) + 1e-30); }
static double thd(const std::vector<double>& x, double f0) {
    double h[12] = {}, sum = 0.0;
    for (int k = 1; k < 12; ++k) {
        std::complex<double> s;
        for (size_t i = x.size() - 24000; i < x.size(); ++i) s += x[i] * std::polar(1.0, -kTwoPi * f0 * k * static_cast<double>(i) / kFs);
        h[k] = std::abs(s);
        if (k > 1) sum += h[k] * h[k];
    }
    return std::sqrt(sum) / h[1];
}
static std::vector<double> tone(double f, double a) { std::vector<double> x(48000); for (size_t i = 0; i < x.size(); ++i) x[i] = a * std::sin(kTwoPi * f * static_cast<double>(i) / kFs); return x; }

template <typename Fn> static void blocks(Buffer& b, int block, Fn&& fn) {
    for (int p = 0; p < static_cast<int>(b[0].size()); p += block) {
        float* ch[2] = { b[0].data() + p, b.size() > 1 ? b[1].data() + p : nullptr };
        fn(ch, static_cast<int>(b.size()), std::min(block, static_cast<int>(b[0].size()) - p));
    }
}

TEST("pedals: drives play at unity loudness, differ from each other and distort more with Drive") {
    const auto x = notes(2.0);
    std::vector<std::vector<double>> all;
    for (int t = 0; t < kNumDrives; ++t) {
        const std::string name = driveModels()[static_cast<size_t>(t)].name;
        const auto y = drive(x, t, 5.0);
        if (t > 0) CHECK_MSG(std::fabs(level(y) - level(x)) < 2.5, name + " " + std::to_string(level(y) - level(x)) + " dB");
        for (const auto& o : all) {
            std::vector<double> d = y;
            for (size_t i = 0; i < d.size(); ++i) d[i] -= o[i];
            CHECK_MSG(level(d) > level(y) - 20.0, name);
        }
        all.push_back(y);
        CHECK_MSG(level(drive(x, t, 5.0, 0.0)) < -200.0, name + ": Level 0 is silent");
        if (t != 7) CHECK_MSG(thd(drive(tone(220, 0.01), t, 9.0), 220) > 1.5 * thd(drive(tone(220, 0.01), t, 1.0), 220), name); // the octave is all harmonics anyway
    }
    CHECK(thd(drive(tone(220, 0.1), 0, 3.0), 220) < 0.02);  // the boost is clean
    CHECK(thd(drive(tone(220, 0.1), 5, 7.0), 220) > 0.2);   // the fuzz is not
    CHECK(thd(drive(tone(220, 0.1), 7, 5.0), 220) > 1.0);   // the octave outweighs the fundamental
}

TEST("pedals: drive aliasing stays inside the pedal limits (docs/dsp/nightrig-pedals.md)") {
    const int N = 16384;
    FFT fft; fft.prepare(N);
    const int bin = static_cast<int>(1000.0 * N / kFs) | 1;
    const int factors[] = { 4, 8, 16 };
    const double limits[] = { -50.0, -62.0, -72.0 };
    for (int t = 0; t < kNumDrives; ++t) for (int q = 0; q < 3; ++q) {
        std::vector<double> x(3 * static_cast<size_t>(N));
        for (size_t i = 0; i < x.size(); ++i) x[i] = 0.5 * std::sin(kTwoPi * static_cast<double>((static_cast<long long>(i) * bin) % N) / N);
        const auto y = drive(x, t, 5.0, 5.0, factors[q]);
        std::vector<std::complex<float>> w(static_cast<size_t>(N));
        for (int i = 0; i < N; ++i) {
            const double a = kTwoPi * i / N;
            w[static_cast<size_t>(i)] = static_cast<float>(y[static_cast<size_t>(2 * N + i)] * (0.35875 - 0.48829 * std::cos(a) + 0.14128 * std::cos(2 * a) - 0.01168 * std::cos(3 * a)));
        }
        fft.forward(w.data());
        double alias = 0.0, peak = 0.0;
        for (int b = 10; b < static_cast<int>(20000.0 * N / kFs); ++b) {
            int r = b % bin; r = std::min(r, bin - r);
            const double m = static_cast<double>(std::abs(w[static_cast<size_t>(b)]));
            if (r > 4) alias = std::max(alias, m); else peak = std::max(peak, m);
        }
        CHECK_MSG(db(alias / peak) < limits[q], std::string(driveModels()[static_cast<size_t>(t)].name) + " x" + std::to_string(factors[q]) + ": " + std::to_string(db(alias / peak)));
    }
}

TEST("pedals: compressor evens out dynamics at steady loudness") {
    auto run = [](double sustain, double amplitude) {
        Compressor c; c.prepare(kFs); c.reset(true);
        auto x = tone(220, amplitude);
        for (size_t i = 0; i < x.size(); i += 32) c.process(&x[i], 32, true, sustain, 5.0);
        return level({ x.begin() + 24000, x.end() });
    };
    const double range = run(6, 0.3) - run(6, 0.03);
    CHECK_MSG(range > 3.0 && range < 8.0, std::to_string(range)); // 20 dB in
    const auto x = notes(2.0);
    for (double s : { 0.0, 4.0, 10.0 }) {
        Compressor c; c.prepare(kFs); c.reset(true);
        auto y = x; for (size_t i = 0; i < y.size(); i += 32) c.process(&y[i], 32, true, s, 5.0);
        CHECK_MSG(std::fabs(level(y) - level(x)) < 3.0, std::to_string(s) + ": " + std::to_string(level(y) - level(x)));
    }
}

TEST("pedals: wah peak follows the pedal and the playing") {
    auto gain = [](bool manual, double position, double f, double amplitude) {
        Wah w; w.prepare(kFs); w.reset(true);
        auto x = tone(f, amplitude); const double in = level(x);
        for (size_t i = 0; i < x.size(); i += 32) w.process(&x[i], 32, true, manual, position, 7.0);
        return level({ x.begin() + 24000, x.end() }) - in;
    };
    CHECK(gain(true, 0, 350, 0.1) > gain(true, 0, 2300, 0.1) + 12.0);
    CHECK(gain(true, 10, 2300, 0.1) > gain(true, 10, 350, 0.1) + 8.0);
    CHECK(gain(false, 0, 1600, 0.15) > gain(false, 0, 1600, 0.005) + 8.0); // auto: opens with picking
}

TEST("pedals: delay repeats on time, ping-pong alternates, repeats ring out after switching off") {
    for (bool ping : { false, true }) {
        Delay d; d.prepare(kFs); d.reset(true, 0.25);
        Buffer b(2, std::vector<float>(48000, 0.0f)); b[0][0] = b[1][0] = 0.5f;
        int pos = 0;
        blocks(b, 100, [&](float** ch, int nch, int n) { d.process(ch, nch, n, pos < 6000, 0.25, 0.6, 1.0, 0.5, ping); pos += n; });
        auto peakNear = [&](int c, int at) { float p = 0; for (int i = at - 4; i < at + 40; ++i) p = std::max(p, std::fabs(b[static_cast<size_t>(c)][static_cast<size_t>(i)])); return p; };
        CHECK(b[0][0] == 0.5f);                       // half mix keeps the direct sound
        CHECK(peakNear(0, 12000) > 0.1f);             // the unit was already off here
        CHECK(peakNear(1, 24000) > 0.03f);
        if (ping) { CHECK(peakNear(1, 12000) < 1e-3f); CHECK(peakNear(0, 24000) < 1e-3f); }
        CHECK(rms(b[0], 6000, 11900) < 1e-4);
    }
}

TEST("pedals: reverb decay follows the control and the tail survives switching off") {
    for (int t = 0; t < static_cast<int>(ReverbType::kCount); ++t)
        for (double decay : { 0.6, 2.5 }) {
            Reverb r; r.prepare(kFs); r.reset(true, t);
            Buffer b(2, std::vector<float>(static_cast<size_t>(kFs * decay * 1.3), 0.0f)); b[0][0] = b[1][0] = 0.5f;
            int pos = 0;
            blocks(b, 128, [&](float** ch, int nch, int n) { r.process(ch, nch, n, pos < 4800, t, decay, 0.5, 1.0); pos += n; });
            std::vector<double> e(b[0].size()); double a = 0.0;
            for (size_t i = e.size(); i-- > 0;) { a += static_cast<double>(b[0][i]) * b[0][i]; e[i] = a; }
            size_t i5 = 0, i25 = 0;
            while (10 * std::log10(e[i5] / e[0]) > -5) ++i5;
            while (10 * std::log10(e[i25] / e[0]) > -25) ++i25;
            const double rt = 3.0 * static_cast<double>(i25 - i5) / kFs;
            CHECK_MSG(rt > 0.6 * decay && rt < 1.15 * decay, "type " + std::to_string(t) + " decay " + std::to_string(decay) + ": " + std::to_string(rt));
            double lr = 0, ll = 0, rr = 0;
            for (size_t i = 0; i < b[0].size(); ++i) { lr += b[0][i] * b[1][i]; ll += b[0][i] * b[0][i]; rr += b[1][i] * b[1][i]; }
            CHECK(std::fabs(lr / std::sqrt(ll * rr)) < 0.3); // wide
        }
}

// --- inside the amplifier -----------------------------------------------------
TEST("pedals: every switch and type change is click-free, off is bit-identical to no pedals") {
    struct Change { const char* id; float from, to; const char* on; };
    std::vector<Change> changes;
    for (const char* s : kSwitches) { changes.push_back({ s, 0, 1, nullptr }); changes.push_back({ s, 1, 0, nullptr }); }
    changes.push_back({ "drive.type", 0, 1, "drive.on" }); changes.push_back({ "mod.type", 0, 3, "mod.on" });
    changes.push_back({ "mod.type", 1, 2, "mod.on" }); changes.push_back({ "reverb.type", 0, 3, "reverb.on" });
    changes.push_back({ "delay.mode", 0, 1, "delay.on" }); changes.push_back({ "wah.mode", 0, 1, "wah.on" });
    // Continuous controls: a sudden full move is the worst case of automation.
    const size_t firstControl = changes.size();
    for (const auto& c : { Change{ "reverb.decay", 8, 0.2f, "reverb.on" }, Change{ "reverb.decay", 0.5f, 8, "reverb.on" }, Change{ "reverb.tone", 0, 10, "reverb.on" },
                           Change{ "drive.level", 3, 7, "drive.on" }, Change{ "drive.level", 7, 4, "drive.on" }, Change{ "drive.gain", 0, 5, "drive.on" }, Change{ "drive.tone", 0, 10, "drive.on" },
                           Change{ "delay.tone", 0, 10, "delay.on" }, Change{ "delay.mix", 0, 5, "delay.on" }, Change{ "comp.level", 3, 7, "comp.on" } }) changes.push_back(c);
    for (int block : { 64, 2048, 4096 }) for (size_t k = 0; k < changes.size(); ++k) {
        const auto& ch = changes[k];
        NightrigAmp m; setParam(m, "amp.head", 1); setParam(m, "amp.gain", 2); setParam(m, "cab.on", 0); setParam(m, "drive.gain", 1);
        if (ch.on) setParam(m, ch.on, 1);
        if (k >= firstControl) setParam(m, "drive.type", 0);
        setParam(m, ch.id, ch.from);
        m.prepare(kFs, block, 2);
        auto b = sine(2, 73728, 110, kFs, 0.05f);
        int pos = 0;
        blocks(b, block, [&](float** p, int nch, int n) {
            if (pos == 49152) setParam(m, ch.id, ch.to);
            ProcessContext ctx; ctx.channels = p; ctx.numChannels = nch; ctx.numSamples = n; m.process(ctx); pos += n;
        });
        double steady = 0.0, worst = 0.0;
        for (size_t i = 24000; i < b[0].size(); ++i) {
            const double d = std::fabs(static_cast<double>(b[0][i]) - 2.0 * b[0][i - 1] + b[0][i - 2]);
            if (i < 49100 || i > 66000) steady = std::max(steady, d); else worst = std::max(worst, d);
        }
        // Controls ramp for 30 ms or longer; the corners of such a ramp are allowed to show a little more.
        CHECK_MSG(worst < (k < firstControl ? 4.0 : 12.0) * steady + 2e-5, std::string(ch.id) + " to " + std::to_string(ch.to) + " block " + std::to_string(block) + ": " + std::to_string(worst) + " vs " + std::to_string(steady));
    }
    auto play = [](bool touched) {
        NightrigAmp m;
        if (touched) for (const char* id : { "comp.sustain", "wah.position", "drive.gain", "mod.depth", "delay.mix", "reverb.mix" }) setParam(m, id, 9);
        m.prepare(kFs, 256, 2); auto b = noise(2, 24000, 3); render(m, b, 256); return b;
    };
    CHECK(play(false) == play(true));
}

TEST("pedals: each one changes the amplifier's sound; latency stays, tail is reported") {
    auto run = [](const char* on) {
        NightrigAmp m; if (on) setParam(m, on, 1);
        m.prepare(kFs, 256, 2);
        CHECK(m.latencySamples() == Oversampler::latencyForFactor(8));
        const auto x = notes(1.0); Buffer b(2, std::vector<float>(x.begin(), x.end())); render(m, b, 256); return b;
    };
    const auto plain = run(nullptr);
    for (const char* s : kSwitches) {
        const auto y = run(s);
        double d = 0.0; for (size_t i = 0; i < y[0].size(); ++i) d += std::pow(static_cast<double>(y[0][i]) - plain[0][i], 2);
        CHECK_MSG(std::sqrt(d / static_cast<double>(y[0].size())) > 0.03 * rms(plain[0]), s);
        CHECK(run(s) == y); // deterministic
    }
    NightrigAmp m; const double cab = m.tailSeconds();
    setParam(m, "reverb.on", 1); setParam(m, "reverb.decay", 5); CHECK_NEAR(m.tailSeconds(), cab + 5.0, 0.01);
    setParam(m, "delay.on", 1); setParam(m, "delay.feedback", 10); CHECK(m.tailSeconds() > cab + 20.0);
}

TEST("pedals: changing the sample rate of a used instance equals a fresh one") {
    for (float on : { 0.0f, 1.0f }) {
        NightrigAmp used; for (const char* s : kSwitches) setParam(used, s, on);
        for (double sr : { 48000.0, 192000.0, 96000.0, 48000.0, 44100.0, 88200.0, 44100.0 }) {
            NightrigAmp fresh; for (const char* s : kSwitches) setParam(fresh, s, on);
            used.prepare(sr, 256, 2); fresh.prepare(sr, 256, 2);
            auto a = noise(2, 16384, 5), b = a;
            render(used, a, 256); render(fresh, b, 256);
            CHECK_MSG(a == b, std::to_string(sr));
        }
    }
}

TEST("pedals: automating Decay after switching off cannot keep the reverb awake") {
    Reverb r; r.prepare(kFs); r.reset(true, 0);
    Buffer b(2, std::vector<float>(static_cast<size_t>(kFs * 15.0), 0.0f)); b[0][0] = b[1][0] = 0.5f;
    int k = 0;
    blocks(b, 32, [&](float** ch, int nch, int n) { r.process(ch, nch, n, k < 10, 0, k < 6000 && k / 15 % 2 == 0 ? 8.0 : 0.5, 0.5, 1.0); ++k; });
    CHECK(!r.ringing());
}

TEST("pedals: shortening Time or Decay while switching off does not cut an audible tail") {
    // The unit falls idle at exact zero; the last sound before that must already be faint.
    auto lastLevel = [](const Buffer& b) {
        size_t end = b[0].size();
        while (end > 0 && std::fabs(b[0][end - 1]) < 1e-12f) --end;
        float peak = 0.0f;
        for (size_t i = end > 480 ? end - 480 : 0; i < end; ++i) peak = std::max(peak, std::fabs(b[0][i]));
        return db(static_cast<double>(peak));
    };
    for (double feedback : { 0.0, 0.33, 0.9 }) for (int lead : { 0, 1 }) for (double from : { 1.5, 0.38 }) {
        Delay d; d.prepare(kFs); d.reset(true, from);
        Buffer b = sine(2, 48000 * 12, 220, kFs, 0.3f);
        for (auto& c : b) std::fill(c.begin() + 96000, c.end(), 0.0f);
        int k = 0;
        blocks(b, 32, [&](float** ch, int nch, int n) { d.process(ch, nch, n, k < 3000, k < 3000 - lead ? from : 0.02, feedback, 0.5, 1.0, false); ++k; });
        CHECK(!d.ringing());
        CHECK_MSG(lastLevel(b) < -70.0, "delay from " + std::to_string(from) + " feedback " + std::to_string(feedback) + " lead " + std::to_string(lead) + ": " + std::to_string(lastLevel(b)));
    }
    for (int type = 0; type < static_cast<int>(ReverbType::kCount); ++type) {
        Reverb r; r.prepare(kFs); r.reset(true, type);
        Buffer b = sine(2, 48000 * 6, 220, kFs, 0.3f);
        for (auto& c : b) std::fill(c.begin() + 96000, c.end(), 0.0f);
        int k = 0;
        blocks(b, 32, [&](float** ch, int nch, int n) { r.process(ch, nch, n, k < 3000, type, k < 3000 ? 8.0 : 0.2, 0.5, 1.0); ++k; });
        CHECK(!r.ringing());
        CHECK_MSG(lastLevel(b) < -70.0, "reverb " + std::to_string(type) + ": " + std::to_string(lastLevel(b)));
    }
}

TEST("pedals: extreme settings, all rates and block sizes stay finite") {
    for (double sr : { 44100.0, 96000.0, 192000.0 }) for (int block : { 16, 777, 8192 }) for (int variant = 0; variant < 8; ++variant) {
        NightrigAmp m;
        for (const char* s : kSwitches) setParam(m, s, 1);
        for (const char* id : { "comp.sustain", "comp.level", "wah.position", "wah.sense", "drive.gain", "drive.tone", "drive.level", "mod.rate", "mod.depth", "mod.mix",
                                "delay.time", "delay.feedback", "delay.tone", "delay.mix", "reverb.decay", "reverb.tone", "reverb.mix" }) {
            const auto& spec = m.params().spec(m.params().indexOf(id));
            setParam(m, id, variant % 4 == 3 && std::string(id) != "comp.level" && std::string(id) != "drive.level" ? spec.min : spec.max);
        }
        setParam(m, "drive.type", static_cast<float>(variant)); setParam(m, "mod.type", static_cast<float>(variant % 4)); setParam(m, "reverb.type", static_cast<float>(variant % 4));
        setParam(m, "delay.mode", static_cast<float>(variant % 2)); setParam(m, "in.gain", 24);
        setParam(m, "delay.mix", 5); // all wet at 1.5 s would be silent for the whole test
        const int nch = 1 + (variant / 4 + variant) % 2;
        m.prepare(sr, block, nch);
        auto b = noise(nch, 16384, 7, 1.0f);
        b[0][100] = std::numeric_limits<float>::quiet_NaN(); b[0][300] = std::numeric_limits<float>::infinity();
        render(m, b, block);
        bool ok = true;
        for (auto& c : b) for (float v : c) ok &= std::isfinite(v) && std::fabs(v) < 32.0f;
        CHECK_MSG(ok && rms(b[0]) > 1e-4, "sr " + std::to_string(sr) + " block " + std::to_string(block) + " variant " + std::to_string(variant));
    }
}

TEST("pedals: a modulation cancelled during its warm-up leaves nothing behind") {
    Modulation m; m.prepare(kFs); m.reset(false, 0);
    Buffer b = sine(2, 96000, 110, kFs, 0.3f);
    for (auto& c : b) std::fill(c.begin() + 48000, c.end(), 0.0f);
    int pos = 0;
    blocks(b, 32, [&](float** ch, int nch, int n) { m.process(ch, nch, n, pos < 640 || pos >= 48000, 0, 0.8, 0.5, 1.0); pos += n; });
    CHECK(rms(b[0], 48000) < 1e-9);
}

TEST("pedals: a ringing tail is reported and follows longer settings") {
    NightrigAmp m; setParam(m, "reverb.on", 1); setParam(m, "reverb.decay", 0.5f); setParam(m, "reverb.mix", 5);
    m.prepare(kFs, 256, 2);
    auto a = noise(2, 24000, 4); render(m, a, 256);
    const double idle = NightrigAmp().tailSeconds();
    setParam(m, "reverb.on", 0); setParam(m, "reverb.decay", 4);
    Buffer b(2, std::vector<float>(static_cast<size_t>(kFs * 2.0), 0.0f)); render(m, b, 256);
    CHECK(rms(b[0], 86400) > 1e-5);                 // still there after 1.8 s: no sudden end
    CHECK_NEAR(m.tailSeconds(), idle + 4.0, 0.01);
    Buffer c(2, std::vector<float>(static_cast<size_t>(kFs * 5.0), 0.0f)); render(m, c, 256);
    CHECK(rms(c[0], 220000) < 1e-9);
    CHECK_NEAR(m.tailSeconds(), idle, 1e-9);
}

TEST("pedals: delay saturation stays inside the general aliasing budget") {
    // Wet path only, first repeats, tones near the top of a guitar's range; block length as in the amplifier.
    const int N = 16384;
    FFT fft; fft.prepare(N);
    for (double f0 : { 1000.0, 7000.0, 9000.0 }) {
        const int bin = static_cast<int>(f0 * N / kFs) | 1;
        Delay d; d.prepare(kFs); d.reset(true, 0.05);
        Buffer b(1, std::vector<float>(5 * static_cast<size_t>(N)));
        for (size_t i = 0; i < b[0].size(); ++i) b[0][i] = static_cast<float>(0.5 * std::sin(kTwoPi * static_cast<double>((static_cast<long long>(i) * bin) % N) / N));
        blocks(b, 32, [&](float** ch, int nch, int n) { d.process(ch, nch, n, true, 0.05, 0.33, 0.5, 1.0, false); });
        std::vector<std::complex<float>> w(static_cast<size_t>(N));
        for (int i = 0; i < N; ++i) {
            const double t = kTwoPi * i / N;
            w[static_cast<size_t>(i)] = static_cast<float>(b[0][static_cast<size_t>(4 * N + i)] * (0.35875 - 0.48829 * std::cos(t) + 0.14128 * std::cos(2 * t) - 0.01168 * std::cos(3 * t)));
        }
        fft.forward(w.data());
        double alias = 0.0;
        for (int k = 10; k < static_cast<int>(20000.0 * N / kFs); ++k) {
            int r = k % bin; r = std::min(r, bin - r);
            if (r > 4) alias = std::max(alias, static_cast<double>(std::abs(w[static_cast<size_t>(k)])));
        }
        const double level = db(alias / static_cast<double>(std::abs(w[static_cast<size_t>(bin)])));
        CHECK_MSG(level < -100.0, std::to_string(f0) + " Hz: " + std::to_string(level));
    }
}

TEST("pedals: an amplifier state from before the pedalboard loads with every pedal off") {
    std::ifstream f(std::string(NIGHTRIG_GOLDEN_DIR) + "/amp_state_v1.nrstate"); REQUIRE(f.good());
    std::stringstream text; text << f.rdbuf();
    NightrigAmp m; for (const char* s : kSwitches) setParam(m, s, 1);
    CHECK(m.loadState(text.str()).ok);
    CHECK(m.params().getInt(m.params().indexOf("amp.head")) == 3);
    for (const char* s : kSwitches) CHECK_MSG(!m.params().getBool(m.params().indexOf(s)), s);
}

TEST("golden: pedal reference renders match stored fingerprints") {
    std::map<std::string, std::vector<double>> now;
    const auto x = notes(1.0);
    auto add = [&](const std::string& name, std::initializer_list<std::pair<const char*, float>> settings) {
        NightrigAmp m; setParam(m, "amp.head", 1); setParam(m, "amp.gain", 3);
        for (const auto& [id, v] : settings) setParam(m, id, v);
        m.prepare(kFs, 512, 2);
        Buffer b(2, std::vector<float>(x.begin(), x.end())); render(m, b, 512);
        for (auto& ch : b) for (size_t w = 0; w + 2048 <= ch.size(); w += 2048) now[name].push_back(rms(ch, w, w + 2048));
    };
    add("comp", { { "comp.on", 1 } });
    for (int i = 0; i < 2; ++i) add("wah" + std::to_string(i), { { "wah.on", 1 }, { "wah.mode", static_cast<float>(i) }, { "wah.position", 5 } });
    for (int i = 0; i < kNumDrives; ++i) add("drive" + std::to_string(i), { { "drive.on", 1 }, { "drive.type", static_cast<float>(i) } });
    for (int i = 0; i < 4; ++i) add("mod" + std::to_string(i), { { "mod.on", 1 }, { "mod.type", static_cast<float>(i) }, { "mod.rate", 3 } });
    for (int i = 0; i < 2; ++i) add("delay" + std::to_string(i), { { "delay.on", 1 }, { "delay.mode", static_cast<float>(i) }, { "delay.time", 150 }, { "delay.mix", 5 } });
    for (int i = 0; i < 4; ++i) add("reverb" + std::to_string(i), { { "reverb.on", 1 }, { "reverb.type", static_cast<float>(i) }, { "reverb.mix", 5 } });
    checkFingerprints(std::string(NIGHTRIG_GOLDEN_DIR) + "/pedal_render_fingerprints.txt", "Pedalboard", now);
}

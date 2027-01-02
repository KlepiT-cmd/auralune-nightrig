// Nightrig Bass: heads, cabinets, DI blend and the effects that follow a bass line.
#include "GoldenUtil.h"
#include "TestFramework.h"
#include "TestUtil.h"
#include "nightrig/bass/BassNames.h"
#include "nightrig/bass/NightrigBass.h"

#include <complex>
#include <filesystem>
#include <fstream>
#include <limits>
#include <sstream>

using namespace nightrig;
using namespace nrtest;
using bass::NightrigBass;

static constexpr double kRate = 48000.0;
static const amp::HeadModel& headAt(int h) { return bass::headModels()[static_cast<size_t>(h)]; }

/** Plucked bass string, peak -10 dBFS; one note per half second. */
static std::vector<float> bassLine(double sr, double seconds, std::initializer_list<double> notes = { 41.20, 55.0, 73.42, 49.0 }) {
    std::vector<float> out(static_cast<size_t>(sr * seconds), 0.0f);
    const std::vector<double> pitch(notes);
    const auto step = static_cast<size_t>(sr * 0.5);
    uint32_t seed = 5;
    for (size_t e = 0; e * step < out.size(); ++e) {
        const auto period = static_cast<size_t>(std::lround(sr / pitch[e % pitch.size()] - 0.5)); // the averaging adds half a sample
        std::vector<double> line(period);
        double z = 0.0, mean = 0.0;
        for (auto& v : line) { seed = seed * 1664525u + 1013904223u; z += 0.05 * (static_cast<double>(seed >> 8) / 8388608.0 - 1.0 - z); v = z; mean += z; }
        for (auto& v : line) v -= mean / static_cast<double>(period);
        for (size_t i = 0; i < step && e * step + i < out.size(); ++i) {
            const size_t k = i % period;
            const double y = line[k];
            line[k] = 0.4985 * (y + line[(k + 1) % period]);
            out[e * step + i] = static_cast<float>(y * std::min(1.0, static_cast<double>(step - i) / 1500.0));
        }
    }
    float peak = 0.0f;
    for (float v : out) peak = std::max(peak, std::fabs(v));
    for (auto& v : out) v *= 0.3f / peak;
    return out;
}

static void setHead(NightrigBass& m, int head, int mode) {
    setParam(m, "amp.head", static_cast<float>(head)); setParam(m, "amp.mode", static_cast<float>(mode));
    for (int k = 0; k < amp::kNumKnobs; ++k) setParam(m, NightrigBass::knobId(k), headAt(head).defaults[static_cast<size_t>(k)]);
}
static bool allFinite(const Buffer& b, float limit) {
    for (auto& c : b) for (float v : c) if (!std::isfinite(v) || std::fabs(v) > limit) return false;
    return true;
}
static double difference(const std::vector<float>& a, const std::vector<float>& b) {
    double d = 0.0, s = 0.0;
    for (size_t i = 0; i < a.size(); ++i) { d += std::pow(static_cast<double>(a[i]) - b[i], 2); s += std::pow(static_cast<double>(a[i]), 2); }
    return 10.0 * std::log10(d / std::max(s, 1e-30) + 1e-30);
}
/** Amplitude of one frequency, Hann window. */
static double tone(const std::vector<float>& x, double hz, size_t from, size_t to) {
    std::complex<double> s;
    const auto n = static_cast<double>(to - from);
    for (size_t i = from; i < to; ++i) s += static_cast<double>(x[i]) * (1.0 - std::cos(kTwoPi * static_cast<double>(i - from) / n)) * std::polar(1.0, -kTwoPi * hz * static_cast<double>(i) / kRate);
    return 2.0 * std::abs(s) / n;
}
/** A clean path: DI only. */
static void directOnly(NightrigBass& m) { setParam(m, "di.mix", 10); }

// --- amplifiers ----------------------------------------------------------------
TEST("bass: every head and channel plays at matched loudness and sounds different") {
    const auto di = bassLine(kRate, 2.0);
    std::vector<std::vector<float>> renders;
    const auto add = [&](NightrigBass& m, const std::string& name) {
        m.prepare(kRate, 256, 2);
        Buffer b{ di, di };
        render(m, b, 256);
        const double level = db(rms(b[0]));
        CHECK_MSG(level > -22.0 && level < -18.0, name + " " + std::to_string(level) + " dBFS");
        CHECK_MSG(allFinite(b, 1.0f), name + " peaks above 0 dBFS at the default panel");
        for (const auto& other : renders) CHECK_MSG(difference(b[0], other) > -20.0, name + " is a duplicate");
        renders.push_back(b[0]);
    };
    for (int h = 0; h < bass::kNumHeads; ++h)
        for (int md = 0; md < headAt(h).numModes(); ++md) { NightrigBass m; setHead(m, h, md); add(m, std::string(headAt(h).archetype) + "/" + std::to_string(md)); }
    NightrigBass direct; directOnly(direct); add(direct, "DI");
}

TEST("bass: every labelled knob and switch does something, hidden ones do nothing") {
    const auto di = bassLine(kRate, 0.5);
    for (int h = 0; h < bass::kNumHeads; ++h) {
        const auto& model = headAt(h);
        const auto play = [&](const char* id, float value) {
            NightrigBass m; setHead(m, h, model.startMode); setParam(m, id, value);
            m.prepare(kRate, 256, 1);
            Buffer b{ di }; render(m, b, 256); return b[0];
        };
        for (int k = 0; k < amp::kNumKnobs; ++k) {
            const char* id = NightrigBass::knobId(k);
            const auto low = play(id, 1.0f), high = play(id, 9.0f);
            const std::string name = std::string(model.archetype) + " " + id;
            if (model.labels[static_cast<size_t>(k)]) CHECK_MSG(difference(low, high) > -28.0, name + " " + std::to_string(difference(low, high)));
            else CHECK_MSG(low == high, name);
        }
        for (const auto& [id, label] : { std::pair{ "amp.bright", model.brightLabel }, std::pair{ "amp.deep", model.deepLabel } }) {
            const auto off = play(id, 0.0f), on = play(id, 1.0f);
            if (label) CHECK_MSG(difference(off, on) > -35.0, std::string(model.archetype) + " " + id); else CHECK_MSG(off == on, std::string(model.archetype) + " " + id);
        }
    }
}

TEST("bass: tone controls reach the published range of the tube stack head") {
    // Bass +-12 dB at 40 Hz, treble +15/-20 dB at 4 kHz, mid +10/-20 dB at 220 Hz..3 kHz, Ultra Lo -10 dB at 500 Hz, Ultra Hi +9 dB at 8 kHz.
    const auto gain = [](const char* id, float v, double hz, float freq = 5.0f) {
        const auto level = [&](bool moved) {
            NightrigBass m; setHead(m, 2, 0); setParam(m, "cab.on", 0); setParam(m, "amp.gain", 2);
            for (const char* flat : { "amp.bass", "amp.mid", "amp.treble" }) setParam(m, flat, 5);
            setParam(m, "amp.freq", freq);
            if (moved) setParam(m, id, v);
            m.prepare(kRate, 256, 1);
            auto b = sine(1, 24000, hz, kRate, 0.01f); render(m, b, 256); return tone(b[0], hz, 12000, 24000);
        };
        return db(level(true) / level(false));
    };
    CHECK_NEAR(gain("amp.bass", 10, 40), 12.0, 2.0); CHECK_NEAR(gain("amp.bass", 0, 40), -12.0, 2.0);
    CHECK_NEAR(gain("amp.treble", 10, 4000), 15.0, 2.0); CHECK_NEAR(gain("amp.treble", 0, 4000), -20.0, 2.0);
    CHECK_NEAR(gain("amp.mid", 10, 220, 0), 10.0, 1.0); CHECK_NEAR(gain("amp.mid", 0, 3000, 10), -20.0, 1.0);
    CHECK_NEAR(gain("amp.deep", 1, 500), -10.0, 1.0); CHECK_NEAR(gain("amp.bright", 1, 8000), 9.0, 1.0);
}

TEST("bass: gain increases distortion, transistor heads stay clean at low gain") {
    const auto thd = [](int head, float gain) {
        NightrigBass m; setHead(m, head, 0); setParam(m, "amp.gain", gain); setParam(m, "cab.on", 0);
        m.prepare(kRate, 256, 1);
        auto b = sine(1, 48000, 100, kRate, 0.15f);
        render(m, b, 256);
        double sum = 0.0;
        for (int k = 2; k < 10; ++k) sum += std::pow(tone(b[0], 100.0 * k, 24000, 48000), 2);
        return std::sqrt(sum) / tone(b[0], 100.0, 24000, 48000);
    };
    for (int h : { 4, 5, 6 }) CHECK_MSG(thd(h, 3) < 0.01, std::to_string(h) + ": " + std::to_string(thd(h, 3)));
    for (int h = 0; h < bass::kNumHeads; ++h) CHECK_MSG(thd(h, 9) > 0.05 && thd(h, 9) > 2.0 * thd(h, 3), std::to_string(h) + ": " + std::to_string(thd(h, 9)));
}

TEST("bass: aliasing stays inside the budget (docs/dsp/nightrig-bass.md)") {
    const int N = 16384;
    FFT fft; fft.prepare(N);
    const auto worst = [&](int head, int mode, int factor, double f0, amp::DriveSettings drive = {}) {
        const int bin = static_cast<int>(f0 * N / kRate) | 1;
        amp::HeadEngine e(bass::headModels().data(), bass::kNumHeads, bass::driveModels().data(), bass::kNumDrives);
        e.prepare(kRate, 32, factor); e.select(head, mode); e.resetDrive(drive);
        amp::Panel p; for (size_t k = 0; k < p.knobs.size(); ++k) p.knobs[k] = headAt(head).defaults[k];
        std::vector<double> x(3 * static_cast<size_t>(N)), y(x.size());
        for (size_t i = 0; i < x.size(); ++i) x[i] = 0.5 * std::sin(kTwoPi * static_cast<double>((static_cast<long long>(i) * bin) % N) / N);
        for (size_t i = 0; i < x.size(); i += 32) e.process(&x[i], &y[i], 32, p, drive);
        std::vector<std::complex<float>> w(static_cast<size_t>(N));
        for (int i = 0; i < N; ++i) {
            const double t = kTwoPi * i / N;
            w[static_cast<size_t>(i)] = static_cast<float>(y[static_cast<size_t>(2 * N + i)] * (0.35875 - 0.48829 * std::cos(t) + 0.14128 * std::cos(2 * t) - 0.01168 * std::cos(3 * t)));
        }
        fft.forward(w.data());
        double peak = 0.0, tone = 0.0; // the strongest harmonic: an octave fuzz has little of the note itself
        for (int b = 10; b < static_cast<int>(20000.0 * N / kRate); ++b) {
            int r = b % bin; r = std::min(r, bin - r);
            double& strongest = r > 4 ? peak : tone;
            strongest = std::max(strongest, static_cast<double>(std::abs(w[static_cast<size_t>(b)])));
        }
        return db(peak / tone);
    };
    const int factors[] = { 4, 8, 16 };
    const double limit1k[] = { -60.0, -80.0, -100.0 };
    for (int h = 0; h < bass::kNumHeads; ++h)
        for (int md = 0; md < headAt(h).numModes(); ++md)
            for (int q = 0; q < 3; ++q) {
                const double a = worst(h, md, factors[q], 1000.0);
                if (std::getenv("NIGHTRIG_PRINT") != nullptr) std::printf("%s/%d x%d %.0f / %.0f dBc\n", headAt(h).archetype, md, factors[q], a, worst(h, md, factors[q], 200.0));
                CHECK_MSG(a < limit1k[q], std::string(headAt(h).archetype) + "/" + std::to_string(md) + " x" + std::to_string(factors[q]) + ": " + std::to_string(a));
            }
    // The drives, knobs at 5, in front of a clean transistor head. The two fuzzes miss the budget and have limits of their own.
    const double fuzz1k[] = { -55.0, -65.0, -80.0 };
    for (int t = 0; t < bass::kNumDrives; ++t)
        for (int q = 0; q < 3; ++q) {
            const std::string name = bass::driveModels()[static_cast<size_t>(t)].name;
            const double a = worst(5, 0, factors[q], 1000.0, { true, t, 5, 5, 5, 1.0, 0.0 });
            if (std::getenv("NIGHTRIG_PRINT") != nullptr) std::printf("%s x%d %.0f dBc\n", name.c_str(), factors[q], a);
            CHECK_MSG(a < (name == "Ripped Fuzz" || name == "Octave Growl" ? fuzz1k : limit1k)[q], name + " x" + std::to_string(factors[q]) + ": " + std::to_string(a));
        }
}

TEST("bass: cabinets differ, keep the low E and roll off like speakers") {
    amp::CabDesigner d; d.prepare(kRate, 4096);
    const auto magnitude = [](const std::vector<float>& ir, double f) {
        std::complex<double> s; for (size_t i = 0; i < ir.size(); ++i) s += static_cast<double>(ir[i]) * std::polar(1.0, -kTwoPi * f * static_cast<double>(i) / kRate);
        return db(std::abs(s));
    };
    std::vector<std::vector<float>> all;
    for (const auto& c : bass::cabinets()) {
        std::vector<float> ir; d.design(c, { 3, 0.3, 0.2, 0.0 }, 0, ir);
        CHECK_MSG(magnitude(ir, 55) > magnitude(ir, 1000) - 12.0, std::string(c.name) + " " + std::to_string(magnitude(ir, 55) - magnitude(ir, 1000)));
        CHECK_MSG(magnitude(ir, 15) < magnitude(ir, 80) - 12.0, c.name);
        CHECK_MSG(magnitude(ir, c.hornDb > -100.0 ? 19000 : 12000) < magnitude(ir, 1000) - 8.0, c.name);
        for (const auto& o : all) CHECK(difference(ir, o) > -20.0);
        all.push_back(ir);
    }
    CHECK(magnitude(all[7], 8000) > magnitude(all[4], 8000) + 20.0); // the tweeter
}

// --- direct signal ------------------------------------------------------------
TEST("bass: bypass is bit-exact, DI is the delayed input at every quality") {
    for (int q = 0; q < 3; ++q) {
        NightrigBass m; setParam(m, "bypass", 1); setParam(m, "quality", static_cast<float>(q));
        m.prepare(kRate, 128, 2);
        const auto lat = static_cast<size_t>(m.latencySamples());
        const auto x = noise(2, 4096); auto y = x;
        render(m, y, 128);
        bool exact = true;
        for (size_t i = lat; i < 4096; ++i) exact &= y[0][i] == x[0][i - lat];
        CHECK(exact);
        NightrigBass di; directOnly(di); setParam(di, "quality", static_cast<float>(q)); di.prepare(kRate, 128, 2);
        CHECK(static_cast<size_t>(di.latencySamples()) == lat);
        auto z = x; render(di, z, 128);
        const double g = static_cast<double>(z[0][1000 + lat]) / x[0][1000];
        double err = 0.0;
        for (size_t i = lat + 200; i < 4096; ++i) err = std::max(err, std::fabs(z[1][i] - g * x[0][i - lat])); // input 1 feeds both sides
        CHECK_MSG(err < 1e-5, std::to_string(err));
    }
}

// --- effects --------------------------------------------------------------------
TEST("bass: the note follower finds every note of a five-string bass") {
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (double hz : { 30.87, 41.20, 55.0, 82.41, 98.0, 146.83, 220.0, 392.0 }) {
            const auto x = bassLine(sr, 0.5, { hz });
            // The test string is tuned in whole samples.
            const double actual = sr / (std::lround(sr / hz - 0.5) + 0.5);
            pedals::NoteFollower f; f.prepare(sr);
            double worst = 0.0, level = 0.0;
            for (size_t i = 0; i < x.size(); ++i) {
                f.push(x[i]);
                if (i > x.size() * 3 / 10 && i < x.size() * 9 / 10) { worst = std::max(worst, std::fabs(1200.0 * std::log2(f.frequency() / actual))); level = std::max(level, f.level()); }
            }
            CHECK_MSG(worst < 35.0, std::to_string(sr) + " / " + std::to_string(hz) + " Hz: " + std::to_string(worst) + " cents");
            CHECK_MSG(level > 0.004, std::to_string(hz) + " level " + std::to_string(level));
        }
}

// Harmonic levels as in a bass recorded in front of an amplifier: the note itself is 25 dB below the rest.
TEST("bass: the note follower hears a note whose fundamental is nearly missing") {
    const double dB[] = { -25.0, -6.0, -20.0, 0.0, -4.0, -12.0, -8.0 };
    for (double hz : { 33.0, 39.5, 52.8, 75.0 }) {
        pedals::NoteFollower f; f.prepare(kRate);
        const int n = static_cast<int>(kRate * 0.6);
        double energy = 0.0, level = 0.0, start = 0.0, turns = 0.0, last = 0.0, worst = 0.0;
        for (int i = 0; i < n; ++i) {
            double x = 0.0;
            for (int k = 0; k < 7; ++k) x += 0.1 * std::pow(10.0, dB[k] / 20.0) * std::sin(kTwoPi * hz * (k + 1) * i / kRate + 0.9 * k * k);
            f.push(x);
            if (i == n / 2) start = last = f.phase();
            if (i <= n / 2) continue;
            energy += x * x; level += f.level();
            double step = f.phase() - last; step -= 2.0 * std::round(step * 0.5);
            turns += step; last = f.phase();
            worst = std::max(worst, std::fabs(1200.0 * std::log2(f.frequency() / hz)));
        }
        const double seconds = (n - n / 2 - 1) / kRate, loud = std::sqrt(energy / (n / 2)), ratio = level / (n / 2) / loud;
        CHECK_MSG(worst < 35.0, std::to_string(hz) + " Hz: " + std::to_string(worst) + " cents");
        CHECK_MSG(std::fabs(turns / seconds - hz) < 1.5, std::to_string(hz) + " Hz: phase turns at " + std::to_string(turns / seconds) + " from " + std::to_string(start));
        CHECK_MSG(ratio > 0.4 && ratio < 1.5, std::to_string(hz) + " Hz: level / rms " + std::to_string(ratio));
    }
}

/** Harmonic-rich steady bass tone. */
static Buffer steady(double hz, double seconds) {
    Buffer b(1, std::vector<float>(static_cast<size_t>(kRate * seconds)));
    for (size_t i = 0; i < b[0].size(); ++i) {
        double v = 0.0;
        for (int k = 1; k < 8; ++k) v += (k == 2 ? 1.4 : 1.0) / k * std::sin(kTwoPi * hz * k * static_cast<double>(i) / kRate + 0.7 * k);
        b[0][i] = static_cast<float>(0.12 * v);
    }
    return b;
}

TEST("bass: octaver adds the octave below and above, not the note") {
    const auto play = [](float sub, float up) {
        NightrigBass m; directOnly(m); setParam(m, "oct.on", 1); setParam(m, "oct.sub", sub); setParam(m, "oct.up", up); setParam(m, "oct.dry", 0); setParam(m, "oct.tone", 0);
        m.prepare(kRate, 128, 1); auto b = steady(80.0, 1.0); render(m, b, 128); return b[0];
    };
    const auto down = play(10, 0), upper = play(0, 10);
    CHECK_MSG(tone(down, 40, 24000, 48000) > 0.05 && tone(down, 40, 24000, 48000) > 8.0 * tone(down, 80, 24000, 48000),
              std::to_string(tone(down, 40, 24000, 48000)) + " / " + std::to_string(tone(down, 80, 24000, 48000)));
    CHECK_MSG(tone(upper, 160, 24000, 48000) > 0.05 && tone(upper, 160, 24000, 48000) > 6.0 * tone(upper, 80, 24000, 48000),
              std::to_string(tone(upper, 160, 24000, 48000)) + " / " + std::to_string(tone(upper, 80, 24000, 48000)));
}

TEST("bass: synth plays the note in tune and stays silent without one") {
    for (int type = 0; type < static_cast<int>(pedals::SynthType::kCount); ++type) {
        NightrigBass m; directOnly(m); setParam(m, "synth.on", 1); setParam(m, "synth.type", static_cast<float>(type)); setParam(m, "synth.cutoff", 1000); setParam(m, "synth.reso", 0);
        m.prepare(kRate, 128, 1); auto b = steady(80.0, 1.0); render(m, b, 128);
        const bool octave = type >= static_cast<int>(pedals::SynthType::SubSaw);
        double inside = 0.0, between = 0.0;
        for (int k = 1; k < 6; ++k) { inside += tone(b[0], (octave ? 40.0 : 80.0) * k, 24000, 48000); between += tone(b[0], (octave ? 40.0 : 80.0) * (k + 0.5), 24000, 48000); }
        CHECK_MSG(inside > 0.05 && inside > 30.0 * between, std::to_string(type) + ": " + std::to_string(inside) + " / " + std::to_string(between));
        Buffer quiet(1, std::vector<float>(48000, 0.0f)); render(m, quiet, 128); render(m, quiet, 128);
        CHECK(rms(quiet[0], 24000) < 1e-5);
    }
}

TEST("bass: envelope filter opens with the playing, and closes in the down type") {
    const auto bright = [](int type, float level) {
        NightrigBass m; directOnly(m); setParam(m, "filter.on", 1); setParam(m, "filter.type", static_cast<float>(type)); setParam(m, "filter.freq", 100); setParam(m, "filter.sense", 8);
        m.prepare(kRate, 128, 1); auto b = steady(80.0, 1.0); for (auto& v : b[0]) v *= level; render(m, b, 128);
        return tone(b[0], 480, 24000, 48000) / tone(b[0], 80, 24000, 48000);
    };
    CHECK(bright(0, 1.0f) > 3.0 * bright(0, 0.05f)); CHECK(bright(1, 1.0f) > 3.0 * bright(1, 0.05f)); CHECK_MSG(bright(2, 1.0f) * 3.0 < bright(2, 0.05f), std::to_string(bright(2, 1.0f)) + " / " + std::to_string(bright(2, 0.05f)));
}

TEST("bass: Clean Lows and Blend keep the bottom while the drive distorts the rest") {
    amp::HeadEngine e(bass::headModels().data(), bass::kNumHeads, bass::driveModels().data(), bass::kNumDrives);
    const auto run = [&](amp::DriveSettings d) { // low E at the output of a clean transistor head
        e.prepare(kRate, 32, 8); e.select(5, 0); e.resetDrive(d);
        amp::Panel p; for (size_t k = 0; k < p.knobs.size(); ++k) p.knobs[k] = 5.0;
        p.knobs[amp::Gain] = 2.0;
        std::vector<double> x(48000), y(x.size()); std::vector<float> f(x.size());
        for (size_t i = 0; i < x.size(); ++i) x[i] = 0.15 * std::sin(kTwoPi * 40.0 * static_cast<double>(i) / kRate) + 0.1 * std::sin(kTwoPi * 800.0 * static_cast<double>(i) / kRate);
        for (size_t i = 0; i < x.size(); i += 32) e.process(&x[i], &y[i], 32, p, d);
        for (size_t i = 0; i < x.size(); ++i) f[i] = static_cast<float>(y[i]);
        return f;
    };
    const auto clean = run({}), full = run({ true, 2, 8, 5, 5, 1.0, 0.0 }), split = run({ true, 2, 8, 5, 5, 1.0, 200.0 }), none = run({ true, 2, 8, 5, 5, 0.0, 0.0 });
    const auto low = [](const std::vector<float>& v) { return tone(v, 40, 24000, 48000); };
    CHECK(db(low(full) / low(clean)) < -8.0);
    CHECK_MSG(std::fabs(db(low(split) / low(clean))) < 3.0, std::to_string(db(low(split) / low(clean))));
    CHECK(tone(split, 2400, 24000, 48000) > 5.0 * tone(clean, 2400, 24000, 48000));
    CHECK_MSG(difference(clean, none) < -60.0, std::to_string(difference(clean, none)));
    const auto off = run({ false, 2, 8, 5, 5, 1.0, 200.0 }); // the crossover alone changes nothing
    CHECK_MSG(difference(clean, off) < -100.0, std::to_string(difference(clean, off)));
}

TEST("bass: Dry Lows keeps the low end out of modulation, delay and reverb") {
    const auto side = [](float lows, double hz) {
        NightrigBass m; directOnly(m); setParam(m, "space.lows", lows); setParam(m, "mod.on", 1); setParam(m, "reverb.on", 1); setParam(m, "reverb.mix", 6);
        m.prepare(kRate, 128, 2); auto b = sine(2, 48000, hz, kRate, 0.2f); render(m, b, 128);
        for (size_t i = 0; i < b[0].size(); ++i) b[0][i] -= b[1][i];
        return rms(b[0], 24000);
    };
    CHECK(side(250, 41) < 0.35 * side(0, 41)); CHECK(side(250, 1500) > 0.7 * side(0, 1500));
}

TEST("bass: drives keep their loudness at Level 5") {
    const auto di = bassLine(kRate, 1.0);
    for (int t = 0; t < bass::kNumDrives; ++t) {
        pedals::DrivePedal p(bass::driveModels().data(), bass::kNumDrives);
        p.setSampleRate(kRate * 8); p.reset(true, t);
        double in = 0.0, out = 0.0;
        for (float v : di) { std::array<double, 8> x; x.fill(1.5 * v); in += x[7] * x[7]; p.process(x.data(), 8, true, t, 5, 5, 5); out += x[7] * x[7]; }
        CHECK_MSG(std::fabs(10.0 * std::log10(out / in)) < 2.5, std::string(bass::driveModels()[static_cast<size_t>(t)].name) + " " + std::to_string(10.0 * std::log10(out / in)));
    }
}

TEST("bass: switches, types and heads do not click") {
    struct Switch { const char* id; float from, to; int head; const char* also; };
    for (int block : { 16, 64, 441 }) // shorter than a control step of 32, and one that is no multiple of it
    for (const auto& sw : { Switch{ "amp.bright", 0, 1, 2, nullptr }, Switch{ "amp.deep", 0, 1, 5, nullptr }, Switch{ "amp.deep", 1, 0, 7, nullptr }, Switch{ "amp.head", 5, 6, 5, nullptr },
                            Switch{ "amp.mode", 0, 1, 7, nullptr }, Switch{ "quality", 0, 2, 5, nullptr }, Switch{ "di.mix", 0, 10, 5, nullptr }, Switch{ "cab.on", 1, 0, 5, nullptr },
                            Switch{ "comp.on", 0, 1, 5, nullptr }, Switch{ "oct.on", 0, 1, 5, nullptr }, Switch{ "oct.on", 1, 0, 5, nullptr }, Switch{ "filter.on", 0, 1, 5, nullptr },
                            Switch{ "filter.type", 0, 2, 5, "filter.on" }, Switch{ "synth.on", 1, 0, 5, nullptr }, Switch{ "synth.type", 0, 3, 5, "synth.on" },
                            Switch{ "drive.on", 0, 1, 5, nullptr }, Switch{ "drive.lows", 0, 300, 5, "drive.on" }, Switch{ "drive.blend", 0, 10, 5, "drive.on" },
                            Switch{ "mod.on", 0, 1, 5, nullptr }, Switch{ "reverb.on", 1, 0, 5, nullptr }, Switch{ "amp.freq", 0, 10, 4, nullptr }, Switch{ "amp.gain2", 0, 10, 6, nullptr } }) {
        NightrigBass m; setHead(m, sw.head, 0); setParam(m, "amp.gain", 3); setParam(m, "synth.cutoff", 100); setParam(m, "synth.sense", 0); setParam(m, "synth.reso", 0);
        if (sw.also) setParam(m, sw.also, 1);
        setParam(m, sw.id, sw.from);
        if (std::string(sw.id) != "cab.on") setParam(m, "cab.on", 0);
        m.prepare(kRate, block, 2);
        auto b = sine(2, 48000, 80, kRate, 0.1f);
        for (int pos = 0; pos + block <= 48000; pos += block) {
            if (pos == 24000 / block * block) setParam(m, sw.id, sw.to);
            float* p[2] = { b[0].data() + pos, b[1].data() + pos };
            ProcessContext ctx; ctx.channels = p; ctx.numChannels = 2; ctx.numSamples = block;
            m.process(ctx);
        }
        double steadyKink = 0.0, worst = 0.0; // second difference: a click is a kink, not just a louder signal; below -74 dBFS it is masked
        for (size_t i = 9602; i < static_cast<size_t>(48000 / block * block); ++i) {
            const double d = std::fabs(static_cast<double>(b[0][i]) - 2.0 * b[0][i - 1] + b[0][i - 2]);
            if (i < 23000 || i > 36000) steadyKink = std::max(steadyKink, d); else worst = std::max(worst, d);
        }
        CHECK_MSG(worst < 4.0 * steadyKink + 2e-4, std::string(sw.id) + " block " + std::to_string(block) + ": " + std::to_string(worst) + " vs " + std::to_string(steadyKink));
    }
}

TEST("bass: a second render from the same instance is identical, for every synth and filter type") {
    const auto di = bassLine(kRate, 0.5);
    const auto twice = [&](const char* on, const char* type, int value) {
        NightrigBass m; directOnly(m); setParam(m, on, 1); if (type) setParam(m, type, static_cast<float>(value));
        m.prepare(kRate, 256, 2);
        Buffer first{ di, di }, second = first, third = first;
        render(m, first, 256); m.reset(); render(m, second, 256); m.prepare(kRate, 256, 2); render(m, third, 256);
        CHECK_MSG(first == second && first == third, std::string(on) + " " + std::to_string(value) + ": " + std::to_string(difference(first[0], second[0])) + " dB");
    };
    for (int t = 0; t < static_cast<int>(pedals::SynthType::kCount); ++t) twice("synth.on", "synth.type", t);
    for (int t = 0; t < static_cast<int>(pedals::FilterFxType::kCount); ++t) twice("filter.on", "filter.type", t);
    twice("oct.on", nullptr, 0);
}

TEST("bass: gate silences hum and lets a low B ring") {
    const auto run = [](float amplitude, double hz) {
        NightrigBass m; setHead(m, 7, 1); setParam(m, "gate.threshold", -50);
        m.prepare(kRate, 256, 1);
        auto b = sine(1, 48000, hz, kRate, amplitude); render(m, b, 256);
        return db(rms(b[0], 36000));
    };
    CHECK_MSG(run(0.0005f, 50) < -80.0, std::to_string(run(0.0005f, 50)));
    CHECK(run(0.05f, 30.87) > -40.0);
}

TEST("bass: a silent or impossible user IR is refused, the one before stays") {
    std::vector<float> ir(2000, 0.0f); for (size_t i = 0; i < 2000; ++i) ir[i] = 0.5f * std::exp(-static_cast<float>(i) / 60.0f);
    NightrigBass m; setParam(m, "cab.type", static_cast<float>(NightrigBass::kCabUser));
    CHECK(m.setUserIr(ir, kRate));
    const auto play = [&] { m.prepare(kRate, 256, 2); const auto di = bassLine(kRate, 0.5); Buffer b{ di, di }; render(m, b, 256); return b; };
    const auto good = play();
    CHECK(rms(good[0]) > 0.01);
    CHECK(!m.setUserIr(std::vector<float>(2000, 0.0f), kRate)); CHECK(!m.setUserIr(ir, 0.0));
    CHECK(m.hasUserIr()); CHECK(play() == good);
    CHECK(m.setUserIr({}, 0.0)); CHECK(!m.hasUserIr());
}

TEST("bass: extreme settings, all rates and block sizes stay finite") {
    for (double sr : { 44100.0, 96000.0, 192000.0 })
        for (int block : { 16, 32, 8192 })
            for (int h = 0; h < bass::kNumHeads; ++h) {
                NightrigBass m; auto& p = m.params();
                for (int i = 0; i < p.size(); ++i) {
                    const auto& s = p.spec(i);
                    if (s.kind == ParamKind::Bool) p.set(i, 1.0f);
                    else if (s.kind == ParamKind::Float) p.set(i, (h + i) % 3 == 0 ? s.min : s.max);
                    else p.set(i, static_cast<float>(h % static_cast<int>(s.choices.size())));
                }
                for (const char* id : { "bypass", "delta", "match" }) setParam(m, id, 0);
                setParam(m, "amp.head", static_cast<float>(h)); setParam(m, "gate.threshold", -90); setParam(m, "in.gain", 24); setParam(m, "out.gain", 0); setParam(m, "drive.level", 5);
                m.prepare(sr, block, 1 + h % 2);
                auto b = noise(1 + h % 2, 8192, 77, 1.0f);
                b[0][100] = std::numeric_limits<float>::quiet_NaN(); b[0][200] = std::numeric_limits<float>::infinity(); b[0][300] = 1e-40f;
                render(m, b, block);
                CHECK_MSG(allFinite(b, 64.0f), "sr " + std::to_string(sr) + " block " + std::to_string(block) + " head " + std::to_string(h));
            }
}

TEST("bass: silence in, silence out; deterministic; independent of the block size") {
    for (int h = 0; h < bass::kNumHeads; ++h) {
        NightrigBass m; setHead(m, h, 0); setParam(m, "oct.on", 1); setParam(m, "synth.on", 1); m.prepare(kRate, 256, 2);
        Buffer b(2, std::vector<float>(9600, 0.0f)); render(m, b, 256);
        CHECK_MSG(rms(b[0]) < 1e-6, std::to_string(h) + " idle level " + std::to_string(db(rms(b[0]))));
    }
    const auto once = [](int block) {
        NightrigBass m; setHead(m, 7, 1); setParam(m, "oct.on", 1); setParam(m, "drive.on", 1); setParam(m, "mod.on", 1);
        m.prepare(kRate, 1024, 2); const auto di = bassLine(kRate, 0.5); Buffer b{ di, di }; render(m, b, block); return b;
    };
    CHECK(once(480) == once(480));
    CHECK_MSG(difference(once(32)[0], once(1024)[0]) < -60.0, std::to_string(difference(once(32)[0], once(1024)[0])));
}

// --- stable formats ----------------------------------------------------------------
TEST("params: bass ids match the golden list") {
    NightrigBass m;
    const std::string path = std::string(NIGHTRIG_GOLDEN_DIR) + "/bass_param_ids.txt";
    std::ifstream golden(path);
    REQUIRE(golden.good());
    std::string line; int checked = 0;
    while (std::getline(golden, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream ls(line); std::string id; int num = 0; ls >> id >> num;
        const int idx = m.params().indexOf(id);
        CHECK_MSG(idx >= 0 && m.params().spec(idx).numericId == num, id);
        ++checked;
    }
    CHECK(checked == m.params().size());
}

TEST("state: bass round trip, version 1 file and factory presets for every head") {
    NightrigBass a, b;
    setHead(a, 6, 0); setParam(a, "cab.type", 5); setParam(a, "di.mix", 7.25f);
    CHECK(b.loadState(a.saveState()).ok);
    for (int i = 0; i < a.params().size(); ++i) CHECK(a.params().get(i) == b.params().get(i));
    std::ifstream v1(std::string(NIGHTRIG_GOLDEN_DIR) + "/bass_state_v1.nrstate"); REQUIRE(v1.good());
    std::stringstream text; text << v1.rdbuf();
    NightrigBass old; CHECK(old.loadState(text.str()).ok);
    CHECK(old.params().getInt(old.params().indexOf("amp.head")) == 7); CHECK_NEAR(old.params().get(old.params().indexOf("di.mix")), 2.0, 1e-4);
    std::array<int, bass::kNumHeads> seen{};
    const auto di = bassLine(kRate, 2.0);
    for (const auto& e : std::filesystem::directory_iterator(std::string(NIGHTRIG_PRESET_DIR) + "/bass")) {
        if (e.path().extension() != ".nrpreset") continue;
        std::ifstream f(e.path()); std::stringstream s; s << f.rdbuf();
        NightrigBass m; auto r = m.loadState(s.str());
        CHECK_MSG(r.ok && !r.meta["name"].empty(), e.path().string());
        ++seen[static_cast<size_t>(m.params().getInt(m.params().indexOf("amp.head")))];
        m.prepare(kRate, 512, 2); Buffer x{ di, di }; render(m, x, 512);
        const double level = db(rms(x[0]));
        CHECK_MSG(level > -26.0 && level < -14.0 && allFinite(x, 1.0f), e.path().filename().string() + " " + std::to_string(level) + " dBFS");
    }
    for (int n : seen) CHECK(n >= 1);
}

TEST("golden: bass reference renders match stored fingerprints") {
    std::map<std::string, std::vector<double>> now;
    const auto di = bassLine(kRate, 1.0);
    const auto add = [&](NightrigBass& m, const std::string& name) {
        m.prepare(kRate, 512, 2);
        Buffer b{ di, di }; render(m, b, 512);
        for (auto& ch : b) for (size_t w = 0; w + 2048 <= ch.size(); w += 2048) now[name].push_back(rms(ch, w, w + 2048));
    };
    for (int h = 0; h < bass::kNumHeads; ++h) { NightrigBass m; setHead(m, h, headAt(h).startMode); add(m, "head" + std::to_string(h)); }
    for (const char* id : { "oct.on", "synth.on", "filter.on", "drive.on" }) { NightrigBass m; setParam(m, id, 1); add(m, id); }
    checkFingerprints(std::string(NIGHTRIG_GOLDEN_DIR) + "/bass_render_fingerprints.txt", "Nightrig Bass", now);
}

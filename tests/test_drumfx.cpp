// Nightrig Drum FX: gate, voice, compressor, drives, hit layer, gated reverb and the whole chain.
#include "TestFramework.h"
#include "TestUtil.h"
#include "GoldenUtil.h"
#include "nightrig/core/FFT.h"
#include "nightrig/drumfx/NightrigDrumFx.h"

#include <complex>
#include <filesystem>
#include <limits>

using namespace nightrig;
using namespace nrtest;
using namespace nightrig::drumfx;

static constexpr double kFs = 48000.0;
static const char* const kSwitches[] = { "gate.on", "comp.on", "drive.on", "layer.on", "lofi.on", "chop.on", "mod.on", "delay.on", "reverb.on" };

static void neutral(NightrigDrumFx& m) {
    for (const char* s : kSwitches) setParam(m, s, 0);
    for (int k = 1; k < kNumVoiceKnobs; ++k) setParam(m, NightrigDrumFx::voiceKnobId(k), 5.0f);
}
static void starter(NightrigDrumFx& m, int drum) { for (const auto& [id, v] : NightrigDrumFx::starterSettings(drum)) setParam(m, id.c_str(), v); }
static double loudness(const Buffer& b) { return 10.0 * std::log10(std::pow(rms(b[0]), 2) + std::pow(rms(b.back()), 2) + 1e-30); }
static Buffer minus(Buffer a, const Buffer& b) { for (size_t c = 0; c < a.size(); ++c) for (size_t i = 0; i < a[c].size(); ++i) a[c][i] -= b[c][i]; return a; }
static double peak(const std::vector<float>& x, size_t from, size_t to) { double p = 0.0; for (size_t i = from; i < to; ++i) p = std::max(p, std::fabs(static_cast<double>(x[i]))); return p; }
static double amplitude(const std::vector<float>& x, double f, size_t from, size_t count) {
    std::complex<double> s;
    for (size_t i = 0; i < count; ++i) s += static_cast<double>(x[from + i]) * (0.5 - 0.5 * std::cos(kTwoPi * static_cast<double>(i) / static_cast<double>(count))) * std::polar(1.0, -kTwoPi * f * static_cast<double>(i) / kFs);
    return 4.0 * std::abs(s) / static_cast<double>(count);
}

/** A synthesised kit as test signal; levels like a mixed drum track. */
struct Kit {
    Buffer audio;
    uint32_t seed = 9;
    explicit Kit(double seconds) : audio(2, std::vector<float>(static_cast<size_t>(kFs * seconds), 0.0f)) {}
    double noise() { seed = seed * 1664525u + 1013904223u; return static_cast<double>(seed >> 8) / 8388608.0 - 1.0; }
    template <typename F> void add(double at, double length, double left, double right, F&& f) {
        const auto start = static_cast<size_t>(at * kFs);
        for (size_t i = 0; i < static_cast<size_t>(length * kFs) && start + i < audio[0].size(); ++i) {
            const double v = f(static_cast<double>(i) / kFs);
            audio[0][start + i] += static_cast<float>(left * v); audio[1][start + i] += static_cast<float>(right * v);
        }
    }
    void kick(double at, double level = 0.45) {
        double phase = 0.0;
        add(at, 0.45, level, level, [&](double t) { phase += (52.0 + 110.0 * std::exp(-t / 0.013)) / kFs; return std::sin(kTwoPi * phase) * std::exp(-t / 0.11) + 0.12 * noise() * std::exp(-t / 0.004); });
    }
    void snare(double at, double level = 0.40) {
        add(at, 0.35, level, 0.9 * level, [&](double t) { return 0.7 * std::sin(kTwoPi * 195.0 * t) * std::exp(-t / 0.06) + 0.45 * noise() * std::exp(-t / 0.07); });
    }
    void hat(double at, double level = 0.10) {
        double low = 0.0, low2 = 0.0;
        add(at, 0.15, 0.7 * level, level, [&](double t) { const double w = noise(); low += 0.6 * (w - low); const double h = w - low; low2 += 0.6 * (h - low2); return 2.0 * (h - low2) * std::exp(-t / 0.03); });
    }
};
/** Two bars at 120 bpm: kicks on 0 and 1 s (and offbeats), snares on 0.5 and 1.5 s, hats on every eighth. */
static Buffer groove(double seconds = 4.0) {
    Kit k(seconds);
    for (double bar = 0.0; bar < seconds; bar += 2.0) {
        for (double t : { 0.0, 0.75, 1.0 }) k.kick(bar + t);
        for (double t : { 0.5, 1.5 }) k.snare(bar + t);
        for (int e = 0; e < 8; ++e) k.hat(bar + 0.25 * e);
    }
    return k.audio;
}

/** The same recording at a whole multiple of the sample rate: windowed sinc, as a converter does it. */
static std::vector<float> upsampled(const std::vector<float>& x, int times) {
    if (times == 1) return x;
    constexpr int kHalf = 32;
    std::vector<float> y(x.size() * static_cast<size_t>(times));
    for (int phase = 0; phase < times; ++phase) {
        std::array<double, 2 * kHalf> h{};
        for (int k = 0; k < 2 * kHalf; ++k) {
            const double d = static_cast<double>(phase) / times + kHalf - 1 - k;
            h[static_cast<size_t>(k)] = (std::fabs(d) < 1e-9 ? 1.0 : std::sin(kPi * d) / (kPi * d)) * (0.5 + 0.5 * std::cos(kPi * d / (kHalf + 1)));
        }
        for (size_t i = 0; i < x.size(); ++i) {
            double v = 0.0;
            for (size_t k = 0; k < h.size(); ++k) if (i + k + 1 >= kHalf && i + k + 1 - kHalf < x.size()) v += h[k] * x[i + k + 1 - kHalf];
            y[i * static_cast<size_t>(times) + static_cast<size_t>(phase)] = static_cast<float>(v);
        }
    }
    return y;
}
static std::vector<double> hitsIn(const std::vector<float>& x, double sr, HitFocus focus, double level = 1.0) {
    HitDetector d; d.prepare(sr);
    std::vector<double> found;
    for (size_t i = 0; i < x.size(); ++i) if (d.process(level * x[i], focus, dbToGain(-33.0))) found.push_back(static_cast<double>(i) / sr);
    return found;
}

TEST("drumfx: with everything off the track passes bit-identically, only delayed") {
    for (int nch : { 1, 2 }) for (int d = 0; d < kNumDrums; ++d) for (int q = 0; q < 3; ++q) {
        NightrigDrumFx m; neutral(m); setParam(m, "drum.type", static_cast<float>(d)); setParam(m, "quality", static_cast<float>(q));
        m.prepare(kFs, 256, nch);
        const auto in = noise(nch, 8192, 3); auto out = in; render(m, out, 256);
        const auto lat = static_cast<size_t>(m.latencySamples());
        bool same = true;
        for (size_t c = 0; c < in.size(); ++c) for (size_t i = lat; i < in[c].size(); ++i) same &= out[c][i] == in[c][i - lat];
        CHECK_MSG(same, std::string(drums()[static_cast<size_t>(d)].name) + " quality " + std::to_string(q));
    }
}

TEST("drumfx: bypass and delta line up with the wet path; latency is the same in every quality") {
    int latency = -1;
    for (int q = 0; q < 3; ++q) {
        NightrigDrumFx m; setParam(m, "quality", static_cast<float>(q)); setParam(m, "bypass", 1); m.prepare(kFs, 256, 2);
        if (latency < 0) latency = m.latencySamples();
        CHECK(m.latencySamples() == latency);
        const auto in = groove(1.0); auto out = in; render(m, out, 256);
        bool same = true; for (size_t i = static_cast<size_t>(latency); i < in[0].size(); ++i) same &= out[0][i] == in[0][i - static_cast<size_t>(latency)];
        CHECK(same);
        auto peakAt = [&](bool drive) { // the oversampled path must arrive in step with the direct sound
            NightrigDrumFx d; neutral(d); setParam(d, "quality", static_cast<float>(q)); setParam(d, "drive.on", drive); setParam(d, "drive.gain", 0); setParam(d, "drive.tone", 10); d.prepare(kFs, 256, 1);
            Buffer b(1, std::vector<float>(4096)); for (int i = -24; i <= 24; ++i) b[0][static_cast<size_t>(1000 + i)] = static_cast<float>(0.01 * (0.5 + 0.5 * std::cos(kPi * i / 24.0)));
            render(d, b, 256); size_t p = 0; for (size_t i = 0; i < b[0].size(); ++i) if (b[0][i] > b[0][p]) p = i; return static_cast<int>(p);
        };
        CHECK_MSG(std::abs(peakAt(true) - peakAt(false)) <= 1, std::to_string(peakAt(true)) + " vs " + std::to_string(peakAt(false)));
        NightrigDrumFx n; neutral(n); setParam(n, "quality", static_cast<float>(q)); setParam(n, "delta", 1); n.prepare(kFs, 256, 2);
        auto b = groove(0.5); render(n, b, 256); CHECK(rms(b[0]) < 1e-9);
    }
}

TEST("drumfx: every drum starts near unity loudness and sounds different") {
    const auto in = groove();
    std::vector<Buffer> all;
    for (int d = 0; d < kNumDrums; ++d) {
        NightrigDrumFx m; starter(m, d); setParam(m, "gate.on", 0); m.prepare(kFs, 256, 2); // the gates of single drums rightly mute parts of a kit
        auto out = in; render(m, out, 256);
        const std::string name = drums()[static_cast<size_t>(d)].name;
        CHECK_MSG(std::fabs(loudness(out) - loudness(in)) < 4.0, name + " " + std::to_string(loudness(out) - loudness(in)) + " dB");
        for (const auto& o : all) CHECK_MSG(loudness(minus(out, o)) > loudness(out) - 20.0, name);
        all.push_back(out);
        NightrigDrumFx again; starter(again, d); setParam(again, "gate.on", 0); again.prepare(kFs, 256, 2); auto second = in; render(again, second, 256);
        CHECK(second == out); // deterministic, noise included
        for (const auto& [id, v] : drums()[static_cast<size_t>(d)].starter) {
            const int i = m.params().indexOf(id);
            CHECK_MSG(i >= 0 && v >= m.params().spec(i).min && v <= m.params().spec(i).max, name + ": " + id);
        }
    }
    NightrigDrumFx a, b; starter(b, 0); // a fresh plugin opens as the first drum
    for (int i = 0; i < a.params().size(); ++i) CHECK_MSG(a.params().get(i) == b.params().get(i), a.params().spec(i).id);
}

TEST("drumfx: the gate passes the hit untouched, mutes the bleed and listens to the band of its drum") {
    Kit track(2.0); track.snare(0.5); track.snare(1.5); track.hat(1.0, 0.012); track.kick(1.0, 0.012);
    auto run = [&](Buffer b, int drum, float threshold) {
        NightrigDrumFx m; neutral(m); setParam(m, "drum.type", static_cast<float>(drum)); setParam(m, "gate.on", 1); setParam(m, "gate.threshold", threshold); setParam(m, "gate.hold", 60); setParam(m, "gate.release", 100);
        m.prepare(kFs, 256, 2); const auto lat = static_cast<size_t>(m.latencySamples()); for (auto& c : b) c.resize(c.size() + lat); render(m, b, 256); for (auto& c : b) c.erase(c.begin(), c.begin() + static_cast<std::ptrdiff_t>(lat)); return b;
    };
    const auto out = run(track.audio, 2, -26.0f);
    CHECK_NEAR(db(rms(out[0], 24000, 27000) / rms(track.audio[0], 24000, 27000)), 0.0, 0.3);
    CHECK_MSG(db(rms(out[0], 48000, 50000) / rms(track.audio[0], 48000, 50000)) < -50.0, std::to_string(db(rms(out[0], 48000, 50000) / rms(track.audio[0], 48000, 50000))));
    Kit both(2.0); both.kick(0.5); both.hat(1.25, 0.3); // a loud hat does not open the kick gate
    const auto kick = run(both.audio, 1, -28.0f);
    CHECK(db(rms(kick[0], 24000, 28000) / rms(both.audio[0], 24000, 28000)) > -0.7);
    CHECK(db(rms(kick[0], 60000, 62000) / rms(both.audio[0], 60000, 62000)) < -40.0);
}

TEST("drumfx: attack and sustain shape the start and the tail of a hit and leave held sounds alone") {
    Kit hit(1.0); hit.kick(0.25);
    auto run = [](const char* id, float v, Buffer b) { NightrigDrumFx m; neutral(m); setParam(m, id, v); m.prepare(kFs, 256, static_cast<int>(b.size())); render(m, b, 256); return b; };
    const auto flat = run("voice.attack", 5, hit.audio);
    const size_t at = 12040;
    const auto change = [&](const Buffer& b, size_t from, size_t to) { return db(rms(b[0], at + from, at + to) / rms(flat[0], at + from, at + to)); };
    const auto hard = run("voice.attack", 10, hit.audio), soft = run("voice.attack", 0, hit.audio), lng = run("voice.sustain", 10, hit.audio), dry = run("voice.sustain", 0, hit.audio);
    CHECK_MSG(change(hard, 0, 500) > 5.0, std::to_string(change(hard, 0, 500))); CHECK_MSG(change(soft, 0, 500) < -4.0, std::to_string(change(soft, 0, 500)));
    CHECK_NEAR(change(hard, 7200, 14400), 0.0, 0.3);
    CHECK_MSG(change(lng, 7200, 14400) > 4.0, std::to_string(change(lng, 7200, 14400))); CHECK_MSG(change(dry, 7200, 14400) < -4.0, std::to_string(change(dry, 7200, 14400)));
    CHECK_NEAR(change(lng, 0, 500), 0.0, 1.0);
    for (double f : { 60.0, 220.0, 2500.0 }) for (const char* id : { "voice.attack", "voice.sustain" }) {
        const auto y = run(id, 10, sine(1, 72000, f, kFs, 0.2f));
        CHECK_NEAR(db(rms(y[0], 48000) / 0.14142), 0.0, 0.1);
        CHECK_MSG(amplitude(y[0], 2 * f, 48000, 19200) < 0.003 * amplitude(y[0], f, 48000, 19200), std::string(id) + " " + std::to_string(f)); // no ripple distortion
        CHECK_MSG(amplitude(y[0], 3 * f, 48000, 19200) < 0.003 * amplitude(y[0], f, 48000, 19200), std::string(id) + " " + std::to_string(f));
    }
}

TEST("drumfx: body boosts at the tuned frequency, tone lifts the top, width widens") {
    auto gain = [](std::initializer_list<std::pair<const char*, float>> s, double f) {
        NightrigDrumFx m; neutral(m); for (const auto& [id, v] : s) setParam(m, id, v);
        m.prepare(kFs, 256, 1); auto b = sine(1, 48000, f, kFs, 0.1f); render(m, b, 256); return db(rms(b[0], 24000) / 0.070711);
    };
    for (float tune : { 60.0f, 200.0f, 800.0f }) {
        CHECK_NEAR(gain({ { "voice.tune", tune }, { "voice.body", 10 } }, tune), 12.0, 0.2);
        CHECK_NEAR(gain({ { "voice.tune", tune }, { "voice.body", 0 } }, tune), -12.0, 0.2);
        CHECK(std::fabs(gain({ { "voice.tune", tune }, { "voice.body", 10 } }, 8.0 * tune)) < 2.5);
    }
    CHECK(gain({ { "voice.tone", 10 } }, 16000) > 6.0); CHECK(std::fabs(gain({ { "voice.tone", 10 } }, 100)) < 0.2);
    NightrigDrumFx m; neutral(m); setParam(m, "voice.width", 0); m.prepare(kFs, 256, 2); auto b = groove(1.0); render(m, b, 256);
    CHECK(rms(minus(b, { b[1], b[0] })[0]) < 1e-6);
}

TEST("drumfx: the compressor evens out loud hits, keeps the picture and its Mix goes parallel") {
    Kit k(3.0); k.snare(0.5, 0.6); k.snare(1.5, 0.15);
    for (size_t i = 0; i < k.audio[0].size(); ++i) k.audio[1][i] = 0.25f * k.audio[0][i];
    auto run = [&](float squash, float mix) { NightrigDrumFx m; neutral(m); setParam(m, "comp.on", 1); setParam(m, "comp.squash", squash); setParam(m, "comp.attack", 1); setParam(m, "comp.mix", mix); m.prepare(kFs, 256, 2); auto b = k.audio; render(m, b, 256); return b; };
    const auto range = [](const Buffer& b) { return db(rms(b[0], 24000, 36000) / rms(b[0], 72000, 84000)); };
    CHECK_NEAR(range(k.audio), 12.0, 1.0);
    const auto full = run(8, 10), half = run(8, 5);
    CHECK_MSG(range(full) < 7.0, std::to_string(range(full))); CHECK(range(half) > range(full) + 0.5); CHECK(range(half) < 11.5);
    double worst = 0.0; for (size_t i = 0; i < full[0].size(); ++i) worst = std::max(worst, std::fabs(static_cast<double>(full[1][i]) - 0.25 * full[0][i]));
    CHECK(worst < 1e-6);
    const auto in = groove();
    for (float squash : { 1.0f, 5.0f, 9.0f }) {
        NightrigDrumFx m; neutral(m); setParam(m, "comp.on", 1); setParam(m, "comp.squash", squash); m.prepare(kFs, 256, 2); auto b = in; render(m, b, 256);
        CHECK_MSG(std::fabs(loudness(b) - loudness(in)) < 3.0, std::to_string(squash) + ": " + std::to_string(loudness(b) - loudness(in)));
    }
}

TEST("drumfx: drives stay near the loudness of the kit and distort more with Drive") {
    const auto in = groove();
    const auto harmonics = [](int type, float gain) {
        NightrigDrumFx m; neutral(m); setParam(m, "drive.on", 1); setParam(m, "drive.type", static_cast<float>(type)); setParam(m, "drive.gain", gain); m.prepare(kFs, 256, 1);
        auto b = sine(1, 48000, 220, kFs, 0.25f); render(m, b, 256);
        double sum = 0.0; for (int h = 2; h < 12; ++h) sum += std::pow(amplitude(b[0], 220.0 * h, 24000, 24000), 2);
        return std::sqrt(sum) / amplitude(b[0], 220.0, 24000, 24000);
    };
    for (int t = 0; t < kNumDrumDrives; ++t) {
        const std::string name = drumDriveModels()[static_cast<size_t>(t)].name;
        for (float gain : { 1.0f, 5.0f, 9.0f }) {
            NightrigDrumFx m; neutral(m); setParam(m, "drive.on", 1); setParam(m, "drive.type", static_cast<float>(t)); setParam(m, "drive.gain", gain); m.prepare(kFs, 256, 2);
            auto b = in; render(m, b, 256);
            CHECK_MSG(std::fabs(loudness(b) - loudness(in)) < 5.0, name + " at " + std::to_string(gain) + ": " + std::to_string(loudness(b) - loudness(in)) + " dB");
        }
        CHECK_MSG(harmonics(t, 9) > 1.2 * harmonics(t, 1), name);
    }
    CHECK_MSG(harmonics(0, 2) < 0.05, std::to_string(harmonics(0, 2))); CHECK(harmonics(3, 8) > 0.2);
}

TEST("drumfx: drive aliasing stays inside the budget (docs/dsp/nightrig-drumfx.md)") {
    const int N = 16384, bin = static_cast<int>(1000.0 * N / kFs) | 1;
    FFT fft; fft.prepare(N);
    const double limits[] = { -60.0, -80.0, -100.0 };
    for (int t = 0; t < kNumDrumDrives; ++t) for (int q = 0; q < 3; ++q) {
        NightrigDrumFx m; neutral(m); setParam(m, "drive.on", 1); setParam(m, "drive.type", static_cast<float>(t)); setParam(m, "drive.gain", 5); setParam(m, "quality", static_cast<float>(q));
        m.prepare(kFs, 256, 1);
        Buffer b(1, std::vector<float>(3 * static_cast<size_t>(N)));
        for (size_t i = 0; i < b[0].size(); ++i) b[0][i] = static_cast<float>(0.5 * std::sin(kTwoPi * static_cast<double>((static_cast<long long>(i) * bin) % N) / N));
        render(m, b, 256);
        std::vector<std::complex<float>> w(static_cast<size_t>(N));
        for (int i = 0; i < N; ++i) {
            const double a = kTwoPi * i / N;
            w[static_cast<size_t>(i)] = static_cast<float>(b[0][static_cast<size_t>(2 * N + i)] * (0.35875 - 0.48829 * std::cos(a) + 0.14128 * std::cos(2 * a) - 0.01168 * std::cos(3 * a)));
        }
        fft.forward(w.data());
        double alias = 0.0, top = 0.0;
        for (int k = 10; k < static_cast<int>(20000.0 * N / kFs); ++k) {
            int r = k % bin; r = std::min(r, bin - r);
            const double v = static_cast<double>(std::abs(w[static_cast<size_t>(k)]));
            if (r > 4) alias = std::max(alias, v); else top = std::max(top, v);
        }
        if (std::getenv("NIGHTRIG_PRINT") != nullptr) std::printf("    %s q%d %.1f dBc\n", drumDriveModels()[static_cast<size_t>(t)].name, q, db(alias / top));
        CHECK_MSG(db(alias / top) < limits[q], std::string(drumDriveModels()[static_cast<size_t>(t)].name) + " quality " + std::to_string(q) + ": " + std::to_string(db(alias / top)));
    }
}

TEST("drumfx: the layer finds the kicks and the snares of a kit, each at its own loudness") {
    const auto in = groove();
    struct Case { HitFocus focus; std::vector<double> expected; };
    const Case cases[] = { { HitFocus::Kick, { 0.0, 0.75, 1.0, 2.0, 2.75, 3.0 } }, { HitFocus::Snare, { 0.5, 1.5, 2.5, 3.5 } } };
    for (int times : { 1, 2, 4 }) for (double level : { 0.4, 1.0 }) for (const auto& c : cases) {
        const double sr = times * kFs;
        const auto found = hitsIn(upsampled(in[0], times), sr, c.focus, level);
        bool ok = found.size() == c.expected.size();
        for (size_t i = 0; ok && i < found.size(); ++i) ok = found[i] >= c.expected[i] && found[i] < c.expected[i] + 0.010;
        std::string text = std::to_string(static_cast<int>(c.focus)) + ", " + std::to_string(sr) + " Hz, at " + std::to_string(level) + ":"; for (double f : found) text += " " + std::to_string(f);
        CHECK_MSG(ok, text);
    }
    Kit k(2.0); k.kick(0.5, 0.5); k.kick(1.25, 0.125);
    NightrigDrumFx m; neutral(m); setParam(m, "layer.on", 1); setParam(m, "layer.direct", 0); setParam(m, "layer.sense", 8); m.prepare(kFs, 256, 2);
    auto b = k.audio; render(m, b, 256);
    CHECK_NEAR(db(peak(b[0], 24000, 40000) / peak(b[0], 60000, 76000)), 12.0, 1.5);
    CHECK(peak(b[0], 0, 23900) < 1e-6); // no playing, no sound
}

TEST("drumfx: fast kicks, ringing kicks and snares at high sample rates are all found") {
    // Kicks that still ring when the next one comes; the spacing wanders, so that no phase is left out.
    for (double gap : { 0.110, 0.125, 0.175, 0.250 }) {
        Kit k(0.5 + 32 * gap);
        for (int i = 0; i < 32; ++i) k.kick(0.1 + i * gap + 0.004 * std::sin(2.4 * i), 0.45 + 0.05 * std::sin(1.7 * i));
        for (auto focus : { HitFocus::All, HitFocus::Kick }) { const auto n = hitsIn(k.audio[0], kFs, focus).size(); CHECK_MSG(n == 32, std::to_string(gap) + " s: " + std::to_string(n)); }
        CHECK(hitsIn(k.audio[0], kFs, HitFocus::Snare).empty());
    }
    Kit s(8.0);
    for (int i = 0; i < 16; ++i) s.snare(0.1 + 0.48 * i);
    for (int times : { 1, 2, 4 }) {
        const auto x = upsampled(s.audio[0], times);
        CHECK_MSG(hitsIn(x, times * kFs, HitFocus::Snare).size() == 16, std::to_string(times)); CHECK(hitsIn(x, times * kFs, HitFocus::Kick).empty());
    }
    Kit both(8.0); // a snare 90 to 240 ms after each kick
    for (int i = 0; i < 16; ++i) { both.kick(0.1 + 0.48 * i); both.snare(0.19 + 0.49 * i); }
    CHECK(hitsIn(both.audio[0], kFs, HitFocus::Kick).size() == 16); CHECK(hitsIn(both.audio[0], kFs, HitFocus::Snare).size() == 16);
    Kit roll(4.0); for (int i = 0; i < 32; ++i) roll.snare(0.1 + 0.110 * i + 0.003 * std::sin(2.4 * i));
    CHECK(hitsIn(roll.audio[0], kFs, HitFocus::All).size() >= 31);
    for (double f : { 41.0, 110.0 }) CHECK(hitsIn(sine(1, 96000, f, kFs, 0.3f)[0], kFs, HitFocus::All).size() == 1); // a held note is one hit
}

TEST("drumfx: the layer knows many kinds of kick, alone and together with a snare") {
    struct Shape { const char* name; double hz, bend, bendTime, decay, click; };
    const Shape shapes[] = { { "plain low sine", 50, 0, 0.01, 0.20, 0.0 }, { "plain low sine with click", 45, 0, 0.01, 0.20, 0.15 }, { "long and deep", 49, 50, 0.006, 0.30, 0.05 },
                             { "rock", 60, 40, 0.020, 0.12, 0.30 }, { "wide bend", 50, 180, 0.025, 0.12, 0.15 }, { "very wide bend", 48, 300, 0.018, 0.12, 0.10 } };
    const auto play = [](Kit& k, const Shape& s, double at) {
        double phase = 0.0;
        k.add(at, 0.45, 0.45, 0.45, [&](double t) { phase += (s.hz + s.bend * std::exp(-t / s.bendTime)) / kFs; return (std::sin(kTwoPi * phase) * std::exp(-t / s.decay) + s.click * k.noise() * std::exp(-t / 0.003)) * std::min(1.0, (0.45 - t) / 0.05); });
    };
    for (const auto& s : shapes) {
        Kit k(8.0); for (int i = 0; i < 16; ++i) play(k, s, 0.1 + 0.49 * i);
        const auto kicks = hitsIn(k.audio[0], kFs, HitFocus::Kick).size(), snares = hitsIn(k.audio[0], kFs, HitFocus::Snare).size();
        CHECK_MSG(kicks == 16 && snares == 0, std::string(s.name) + ": " + std::to_string(kicks) + " and " + std::to_string(snares));
    }
    Kit both(8.0); for (int i = 0; i < 16; ++i) { play(both, shapes[3], 0.1 + 0.49 * i); both.snare(0.1 + 0.49 * i); }
    CHECK(hitsIn(both.audio[0], kFs, HitFocus::Kick).size() >= 14);
    Kit other(8.0); // toms that keep their note, and hats
    for (int i = 0; i < 16; ++i) { const double f = 190.0 + 5.0 * i; if (i % 2 == 0) other.hat(0.1 + 0.49 * i, 0.3); else other.add(0.1 + 0.49 * i, 0.45, 0.4, 0.4, [&](double t) { return std::sin(kTwoPi * f * t) * std::exp(-t / 0.15); }); }
    CHECK(hitsIn(other.audio[0], kFs, HitFocus::Kick).empty()); CHECK(hitsIn(other.audio[0], kFs, HitFocus::Snare).empty());
}

TEST("drumfx: layer sounds follow Tune and Decay, end, and stay below the hit") {
    for (int t = 0; t < static_cast<int>(HitSound::kCount); ++t) {
        auto run = [t](float tune, float decay) {
            Kit k(3.0); k.kick(0.25, 0.5);
            NightrigDrumFx m; neutral(m); setParam(m, "layer.on", 1); setParam(m, "layer.direct", 0); setParam(m, "layer.type", static_cast<float>(t)); setParam(m, "layer.tune", tune); setParam(m, "layer.decay", decay);
            m.prepare(kFs, 256, 1); Buffer b = { k.audio[0] }; render(m, b, 256); return b[0];
        };
        const auto brief = run(0, 100), lng = run(0, 1500);
        CHECK_MSG(peak(brief, 12000, 20000) > 0.2 && peak(brief, 12000, 20000) < 0.8, std::to_string(t) + " " + std::to_string(peak(brief, 12000, 20000)));
        CHECK_MSG(rms(lng, 24000, 36000) > 5.0 * rms(brief, 24000, 36000), std::to_string(t));
        CHECK_MSG(peak(lng, 130000, 144000) < 1e-3, std::to_string(t));
    }
    Kit k(2.0); k.kick(0.25, 0.5);
    for (float tune : { 0.0f, 12.0f }) {
        NightrigDrumFx m; neutral(m); setParam(m, "layer.on", 1); setParam(m, "layer.direct", 0); setParam(m, "layer.tune", tune); setParam(m, "layer.decay", 2000); m.prepare(kFs, 256, 1);
        Buffer b = { k.audio[0] }; render(m, b, 256);
        const double f = tune > 0 ? 96.0 : 48.0;
        CHECK(amplitude(b[0], f, 24000, 48000) > 10.0 * amplitude(b[0], f * 1.12, 24000, 48000));
    }
}

TEST("drumfx: the gated reverb blooms and is cut off, the open one rings on") {
    Kit k(2.0); k.snare(0.25, 0.5);
    auto run = [&](int type) { NightrigDrumFx m; neutral(m); setParam(m, "reverb.on", 1); setParam(m, "reverb.type", static_cast<float>(type)); setParam(m, "reverb.decay", 3); setParam(m, "reverb.mix", 5); setParam(m, "reverb.hold", 250); m.prepare(kFs, 256, 2); auto b = k.audio; render(m, b, 256); return b; };
    const auto open = run(1), gated = run(4);
    CHECK_NEAR(db(rms(gated[0], 14400, 22000) / rms(open[0], 14400, 22000)), 0.0, 0.5);     // while the gate holds
    CHECK(rms(open[0], 36000, 48000) > 1e-3);
    CHECK_MSG(rms(gated[0], 36000, 48000) < 1e-6, std::to_string(rms(gated[0], 36000, 48000))); // the snare itself has ended too
}

TEST("drumfx: synced echoes land on the beat of the host") {
    NightrigDrumFx m; neutral(m); setParam(m, "delay.on", 1); setParam(m, "delay.sync", 2); setParam(m, "delay.mix", 5); setParam(m, "delay.feedback", 0); m.prepare(kFs, 480, 1);
    Buffer b(1, std::vector<float>(96000, 0.0f)); for (int i = 0; i < 200; ++i) b[0][static_cast<size_t>(4800 + i)] = 0.5f * static_cast<float>(std::sin(kPi * i / 200.0));
    for (int pos = 0; pos < 96000; pos += 480) { float* p[1] = { b[0].data() + pos }; ProcessContext c; c.channels = p; c.numChannels = 1; c.numSamples = 480; c.bpm = 100.0; c.beat = pos * 100.0 / (60.0 * kFs); c.playing = true; m.process(c); }
    size_t top = 20000; for (size_t i = 20000; i < 96000; ++i) if (std::fabs(b[0][i]) > std::fabs(b[0][top])) top = i;
    CHECK_NEAR(static_cast<double>(top) - 4900.0 - m.latencySamples(), 21600.0, 60.0); // dotted eighth at 100 bpm: 0.45 s
}

TEST("drumfx: every switch, type and knob change is click-free") {
    struct Change { std::string id; float from, to; const char* on; };
    std::vector<Change> hard, soft;
    for (const char* s : kSwitches) if (std::string(s) != "layer.on") { hard.push_back({ s, 0, 1, nullptr }); hard.push_back({ s, 1, 0, nullptr }); }
    for (int k = 1; k < kNumDrums; ++k) hard.push_back({ "drum.type", static_cast<float>(k - 1), static_cast<float>(k), nullptr });
    for (int t = 1; t < kNumDrumDrives; ++t) hard.push_back({ "drive.type", static_cast<float>(t - 1), static_cast<float>(t), "drive.on" });
    for (int t = 1; t < 6; ++t) hard.push_back({ "reverb.type", static_cast<float>(t - 1), static_cast<float>(t), "reverb.on" });
    hard.push_back({ "quality", 0, 2, "drive.on" }); hard.push_back({ "quality", 2, 1, "drive.on" });
    for (const char* id : { "voice.body", "voice.attack", "voice.sustain", "voice.tone", "voice.width" }) { soft.push_back({ id, 0, 10, nullptr }); soft.push_back({ id, 10, 0, nullptr }); }
    soft.push_back({ "voice.tune", 60, 600, nullptr }); soft.push_back({ "voice.tune", 600, 60, nullptr });
    for (const char* id : { "comp.squash", "comp.mix", "comp.level" }) { soft.push_back({ id, 2, 8, "comp.on" }); soft.push_back({ id, 8, 2, "comp.on" }); }
    soft.push_back({ "drive.gain", 1, 8, "drive.on" }); soft.push_back({ "drive.mix", 0, 10, "drive.on" });
    soft.push_back({ "gate.threshold", -50, 0, "gate.on" }); soft.push_back({ "gate.range", 80, 0, "gate.on" });
    soft.push_back({ "delay.sync", 1, 5, "delay.on" }); soft.push_back({ "reverb.hold", 50, 500, "reverb.on" });
    const size_t firstSoft = hard.size();
    hard.insert(hard.end(), soft.begin(), soft.end());
    for (int block : { 64, 2048 }) for (size_t k = 0; k < hard.size(); ++k) {
        const auto& c = hard[k];
        NightrigDrumFx m; neutral(m); setParam(m, "drive.gain", 1); setParam(m, "voice.body", 7); setParam(m, "voice.tone", 7); setParam(m, "gate.threshold", -40);
        if (c.on != nullptr) setParam(m, c.on, 1);
        setParam(m, c.id.c_str(), c.from);
        m.prepare(kFs, block, 2);
        auto b = sine(2, 73728, 110, kFs, 0.2f);
        for (int pos = 0; pos < 73728; pos += block) {
            if (pos == 49152) setParam(m, c.id.c_str(), c.to);
            float* p[2] = { b[0].data() + pos, b[1].data() + pos };
            ProcessContext ctx; ctx.channels = p; ctx.numChannels = 2; ctx.numSamples = std::min(block, 73728 - pos); m.process(ctx);
        }
        double steady = 0.0, worst = 0.0;
        for (size_t i = 24000; i < b[0].size(); ++i) {
            const double d = std::fabs(static_cast<double>(b[0][i]) - 2.0 * b[0][i - 1] + b[0][i - 2]);
            if (i < 49100 || i > 68000) steady = std::max(steady, d); else worst = std::max(worst, d);
        }
        CHECK_MSG(worst < (k < firstSoft ? 4.0 : 12.0) * steady + 2e-5, c.id + " " + std::to_string(c.from) + " to " + std::to_string(c.to) + " block " + std::to_string(block) + ": " + std::to_string(worst) + " vs " + std::to_string(steady));
    }
}

TEST("drumfx: the result does not depend on the host block size") {
    auto run = [](int block) { NightrigDrumFx m; starter(m, 7); m.prepare(kFs, block, 2); auto b = groove(1.0); render(m, b, block); return b; };
    const auto reference = run(32);
    for (int block : { 64, 512, 4096 }) CHECK_MSG(run(block) == reference, std::to_string(block));
}

TEST("drumfx: extreme settings, all rates and block sizes stay finite") {
    for (double sr : { 44100.0, 96000.0, 192000.0 }) for (int block : { 16, 777, 8192 }) for (int v = 0; v < 7; ++v) {
        NightrigDrumFx m;
        for (int i = 0; i < m.params().size(); ++i) {
            const auto& s = m.params().spec(i);
            if (s.kind == ParamKind::Choice) m.params().set(i, static_cast<float>(v % static_cast<int>(s.choices.size())));
            else if (s.kind == ParamKind::Float) m.params().set(i, v % 4 == 3 && s.id != "comp.level" && s.id != "drive.level" && s.id != "layer.direct" ? s.min : s.max);
        }
        for (const char* s : kSwitches) setParam(m, s, 1);
        setParam(m, "in.gain", 24); setParam(m, "out.gain", 0); setParam(m, "delay.mix", 5); setParam(m, "chop.mix", 5);
        const int nch = 1 + v % 2;
        m.prepare(sr, block, nch);
        auto b = noise(nch, 16384, 7, 1.0f);
        b[0][100] = std::numeric_limits<float>::quiet_NaN(); b[0][300] = std::numeric_limits<float>::infinity();
        render(m, b, block);
        bool ok = true; for (auto& c : b) for (float x : c) ok &= std::isfinite(x) && std::fabs(x) <= 64.0f;
        CHECK_MSG(ok && rms(b[0]) > 1e-4, "sr " + std::to_string(sr) + " block " + std::to_string(block) + " variant " + std::to_string(v));
    }
}

TEST("drumfx: changing the sample rate of a used instance equals a fresh one") {
    NightrigDrumFx used; for (const char* s : kSwitches) setParam(used, s, 1);
    for (double sr : { 48000.0, 192000.0, 44100.0, 96000.0 }) {
        NightrigDrumFx fresh; for (const char* s : kSwitches) setParam(fresh, s, 1);
        used.prepare(sr, 256, 2); fresh.prepare(sr, 256, 2);
        auto a = groove(0.4), b = a; render(used, a, 256); render(fresh, b, 256);
        CHECK_MSG(a == b, std::to_string(sr));
    }
}

TEST("drumfx: the reported tail covers layer, echoes and reverb") {
    NightrigDrumFx m; neutral(m); const double idle = m.tailSeconds(); CHECK(idle < 0.15);
    setParam(m, "layer.on", 1); setParam(m, "layer.decay", 1000); CHECK_NEAR(m.tailSeconds(), idle + 1.4, 0.01); setParam(m, "layer.on", 0);
    setParam(m, "reverb.on", 1); setParam(m, "reverb.decay", 4); CHECK_NEAR(m.tailSeconds(), idle + 4.0, 0.01); setParam(m, "reverb.on", 0);
    setParam(m, "delay.on", 1); setParam(m, "delay.sync", 1); setParam(m, "delay.feedback", 5); CHECK(m.tailSeconds() > idle + 4.0);
    Buffer b(1, std::vector<float>(64, 0.1f)); m.prepare(kFs, 64, 1); // a tempo of nearly nothing must not keep the echo time searching
    for (double bpm : { 1e-300, 1e-310 }) { float* p[1] = { b[0].data() }; ProcessContext c; c.channels = p; c.numChannels = 1; c.numSamples = 64; c.bpm = bpm; m.process(c); CHECK(std::isfinite(m.tailSeconds())); }
}

TEST("params: drum fx ids match the golden list") {
    NightrigDrumFx m;
    const std::string path = std::string(NIGHTRIG_GOLDEN_DIR) + "/drumfx_param_ids.txt";
    std::ifstream golden(path); REQUIRE(golden.good());
    std::string line; int checked = 0;
    while (std::getline(golden, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream ls(line); std::string id; int num = 0; ls >> id >> num;
        const int i = m.params().indexOf(id);
        CHECK_MSG(i >= 0 && m.params().spec(i).numericId == num, id);
        ++checked;
    }
    CHECK(checked == m.params().size());
}

TEST("state: drum fx round trip, stored state and factory presets for every drum") {
    NightrigDrumFx a, b; starter(a, 7); setParam(a, "layer.tune", -5); setParam(a, "voice.tune", 72.5f);
    CHECK(b.loadState(a.saveState()).ok);
    for (int i = 0; i < a.params().size(); ++i) CHECK(a.params().get(i) == b.params().get(i));
    std::ifstream f(std::string(NIGHTRIG_GOLDEN_DIR) + "/drumfx_state_v1.nrstate"); REQUIRE(f.good());
    std::stringstream text; text << f.rdbuf();
    NightrigDrumFx c; CHECK(c.loadState(text.str()).ok);
    CHECK(c.params().getInt(c.params().indexOf("drum.type")) == 7); CHECK(c.params().get(c.params().indexOf("layer.tune")) == -5.0f);
    std::array<int, kNumDrums> seen{};
    for (const auto& e : std::filesystem::directory_iterator(std::string(NIGHTRIG_PRESET_DIR) + "/drumfx")) {
        if (e.path().extension() != ".nrpreset") continue;
        std::ifstream p(e.path()); std::stringstream s; s << p.rdbuf();
        NightrigDrumFx m; auto r = m.loadState(s.str());
        CHECK_MSG(r.ok && !r.meta["name"].empty(), e.path().string());
        ++seen[static_cast<size_t>(m.params().getInt(m.params().indexOf("drum.type")))];
        setParam(m, "gate.on", 0);
        const auto in = groove(); auto out = in; m.prepare(kFs, 256, 2); render(m, out, 256);
        CHECK_MSG(std::fabs(loudness(out) - loudness(in)) < 6.0, e.path().filename().string() + " " + std::to_string(loudness(out) - loudness(in)));
    }
    for (int n : seen) CHECK(n >= 1);
}

TEST("golden: drum fx reference renders match stored fingerprints") {
    std::map<std::string, std::vector<double>> now;
    const auto in = groove(1.0);
    auto add = [&](const std::string& name, int drum, std::initializer_list<std::pair<const char*, float>> settings) {
        NightrigDrumFx m; starter(m, drum); for (const auto& [id, v] : settings) setParam(m, id, v);
        m.prepare(kFs, 512, 2); auto b = in; render(m, b, 512);
        for (auto& ch : b) for (size_t w = 0; w + 2048 <= ch.size(); w += 2048) now[name].push_back(rms(ch, w, w + 2048));
    };
    for (int d = 0; d < kNumDrums; ++d) add("drum" + std::to_string(d), d, { { "gate.on", 0 } });
    add("gate", 2, {});
    for (int t = 0; t < kNumDrumDrives; ++t) add("drive" + std::to_string(t), 0, { { "drive.type", static_cast<float>(t) }, { "drive.gain", 6 } });
    for (int t = 0; t < static_cast<int>(HitSound::kCount); ++t) add("layer" + std::to_string(t), 7, { { "layer.type", static_cast<float>(t) }, { "layer.focus", static_cast<float>(t % 3) }, { "layer.direct", 3 } });
    for (int t = 0; t < 6; ++t) add("reverb" + std::to_string(t), 0, { { "reverb.type", static_cast<float>(t) }, { "reverb.mix", 4 } });
    checkFingerprints(std::string(NIGHTRIG_GOLDEN_DIR) + "/drumfx_render_fingerprints.txt", "Nightrig Drum FX", now);
}

/** One 5 ms bump with a peak of 0.5; the right side can be inverted or silent. */
static Buffer bump(int frames, int at, float right = 1.0f) {
    Buffer b(2, std::vector<float>(static_cast<size_t>(frames), 0.0f));
    for (int i = 0; i < 240; ++i) {
        const float v = 0.5f * static_cast<float>(std::sin(kPi * (i + 0.5) / 240.0));
        b[0][static_cast<size_t>(at + i)] = v; b[1][static_cast<size_t>(at + i)] = right * v;
    }
    return b;
}
static void layerOnly(NightrigDrumFx& m, float decayMs) {
    neutral(m); setParam(m, "layer.on", 1); setParam(m, "layer.type", 0); setParam(m, "layer.focus", 0); setParam(m, "layer.direct", 0);
    setParam(m, "layer.sense", 8); setParam(m, "layer.level", 5); setParam(m, "layer.decay", decayMs);
}

TEST("drumfx: the layer never starts before the drum it follows (NR2-04)") {
    const auto onset = [](float direct, float layer) {
        NightrigDrumFx m; layerOnly(m, 300); setParam(m, "layer.direct", direct); setParam(m, "layer.level", layer); m.prepare(kFs, 256, 2);
        Buffer b(2, std::vector<float>(9600, 0.0f)); b[0][4800] = b[1][4800] = 1.0f; render(m, b, 256);
        for (size_t i = 0; i < b[0].size(); ++i) if (std::fabs(b[0][i]) > 0.01f) return static_cast<int>(i);
        return -1;
    };
    const int drum = onset(10, 0), layer = onset(0, 5);
    CHECK_MSG(drum == 4840 && layer >= drum - 2 && layer < drum + 48, std::to_string(drum) + " / " + std::to_string(layer));
}

TEST("drumfx: a layer that is still sounding stays in the reported tail when Decay is shortened (NR-05)") {
    for (const char* change : { "layer.decay", "layer.type", "layer.on" }) {
        NightrigDrumFx m; layerOnly(m, 3000); m.prepare(kFs, 256, 2);
        auto b = bump(5 * 48000, 960);
        size_t reportedEnd = 0;
        for (int pos = 0; pos + 256 <= 5 * 48000; pos += 256) {
            if (pos == 1280) {
                setParam(m, change, std::string(change) == "layer.decay" ? 30.0f : std::string(change) == "layer.type" ? 1.0f : 0.0f);
                if (change[6] == 'd') CHECK(m.tailSeconds() > 3.9);
            }
            float* p[2] = { b[0].data() + pos, b[1].data() + pos };
            ProcessContext ctx; ctx.channels = p; ctx.numChannels = 2; ctx.numSamples = 256; m.process(ctx);
            if (pos == 1280) reportedEnd = static_cast<size_t>(1536 + m.tailSeconds() * kFs);
        }
        CHECK(m.layerHits() == 1);
        CHECK_MSG(peak(b[0], std::min(reportedEnd, b[0].size() - 1), b[0].size()) < 1e-3, change);
        if (change[6] == 'd') CHECK(peak(b[0], 12000, 48000) > 0.5 * peak(b[0], 0, 48000)); // the old sound really goes on
        CHECK(m.tailSeconds() < 1.5 * 3.0);
    }
}

TEST("drumfx: the layer hears any polarity once, without counting a hit twice (NR-07)") {
    const auto run = [](float right) { NightrigDrumFx m; layerOnly(m, 3000); m.prepare(kFs, 256, 2); auto b = bump(48000, 960, right); render(m, b, 256); return std::pair{ m.layerHits(), peak(b[0], 0, 48000) }; };
    const auto same = run(1.0f);
    CHECK(same.first == 1);
    for (float right : { -1.0f, -0.9f, -0.5f, 0.0f, 0.5f }) {
        const auto r = run(right);
        CHECK_MSG(r.first == 1 && r.second > 0.2 * same.second, std::to_string(right) + ": " + std::to_string(r.first) + " hits, peak " + std::to_string(r.second));
    }
    NightrigDrumFx a, b; for (auto* m : { &a, &b }) { layerOnly(*m, 100); m->prepare(kFs, 256, 2); }
    auto x = groove(4.0), y = x; for (float& v : y[1]) v = -v; // the same bars, one side inverted
    render(a, x, 256); render(b, y, 256);
    CHECK_MSG(std::abs(a.layerHits() - b.layerHits()) <= 1, std::to_string(a.layerHits()) + " / " + std::to_string(b.layerHits()));
}

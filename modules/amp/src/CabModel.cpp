#include "nightrig/amp/CabModel.h"
#include "nightrig/core/Biquad.h"
#include "nightrig/core/Platform.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace nightrig::amp {

static const std::array<CabSpec, kNumCabs> kCabs { {
    //  name                               res   Q    thump      body        presence         second           roll  ripple seed
    { "1x12 Open American Alnico",          95, 1.1, 170, -0.5, 420, 1.0, 2300, 3.0, 1.1, 4100, 1.0, 2.2, 4700, 2.6, 11u },
    { "2x12 Open American Ceramic",         85, 1.0, 150, 0.0, 400, -1.5, 2700, 3.5, 1.0, 4600, 2.5, 2.0, 5600, 2.2, 23u },
    { "2x12 Open British Alnico",           88, 1.2, 160, 0.5, 500, 1.0, 2400, 4.0, 1.2, 3900, 3.5, 2.4, 5000, 3.0, 37u },
    { "4x12 Closed British Vintage Green",  80, 1.3, 125, 4.0, 480, 1.5, 2300, 3.5, 1.3, 3500, 1.5, 2.2, 4500, 2.6, 41u },
    { "4x12 Closed British 75W",            78, 1.3, 115, 5.0, 550, -3.0, 2900, 3.0, 1.2, 4400, 3.5, 2.2, 5200, 2.4, 59u },
    { "4x12 Closed British Vintage 30",     76, 1.4, 120, 4.5, 450, 0.5, 2200, 5.0, 1.4, 3700, 2.5, 2.4, 4700, 2.8, 67u },
    { "4x12 Closed Modern High-Power",      70, 1.2, 105, 5.5, 500, -2.0, 3000, 2.0, 1.0, 4800, 1.5, 2.0, 5600, 1.8, 83u },
} };

const CabSpec& cabSpec(int index) noexcept { return kCabs[static_cast<size_t>(std::clamp(index, 0, kNumCabs - 1))]; }

static double bellDb(double f, double fc, double q, double db) noexcept {
    const double x = q * (f / fc - fc / f);
    return db / (1.0 + x * x);
}
static double shelfDb(double f, double fc, double db) noexcept { const double r = (f / fc) * (f / fc); return db * r / (1.0 + r); }

static double unit(unsigned& seed) noexcept { seed = seed * 1664525u + 1013904223u; return static_cast<double>(seed >> 8) / 16777216.0; }

void CabDesigner::prepare(double sampleRate, int irLength) {
    sr_ = sampleRate;
    length_ = irLength;
    size_ = 2048;
    while (size_ < 2 * irLength) size_ *= 2;
    fft_.prepare(size_);
    work_.assign(static_cast<size_t>(size_), {});
    dry_.assign(static_cast<size_t>(length_), 0.0f);
}

void CabDesigner::normalise(std::vector<float>& ir, double fromHz) {
    // Equal energy between fromHz (90 for guitar) and 5 kHz, weighted per octave: cabinets swap at similar loudness.
    std::fill(work_.begin(), work_.end(), std::complex<float>{});
    for (int i = 0; i < length_; ++i) work_[static_cast<size_t>(i)] = ir[static_cast<size_t>(i)];
    fft_.forward(work_.data());
    double sum = 0.0, weight = 0.0;
    for (int b = 1; b < size_ / 2; ++b) {
        const double f = b * sr_ / size_;
        if (f < fromHz || f > 5000.0) continue;
        sum += static_cast<double>(std::norm(work_[static_cast<size_t>(b)])) / f;
        weight += 1.0 / f;
    }
    const double g = sum > 1e-20 ? std::sqrt(weight / sum) : 0.0;
    for (auto& v : ir) v = static_cast<float>(v * g);
}

void CabDesigner::design(const CabSpec& s, const MicSetup& mic, int channel, std::vector<float>& ir) {
    designDry(s, mic);
    addRoom(mic, channel, ir);
}

void CabDesigner::designDry(const CabSpec& s, const MicSetup& mic) {
    // Breakup ripple: many narrow resonances, fixed per speaker type; they
    // shift and shrink as the microphone moves off the cap.
    struct Ripple { double hz, q, db; };
    std::array<Ripple, 26> ripple{};
    unsigned seed = s.seed;
    for (size_t i = 0; i < ripple.size(); ++i) {
        const double t = (static_cast<double>(i) + unit(seed)) / static_cast<double>(ripple.size());
        ripple[i] = { 600.0 * std::pow(18.0, t) * (1.0 + 0.05 * mic.position), 5.0 + 9.0 * unit(seed), 2.0 * s.cone * (unit(seed) - 0.55) };
    }
    const double distanceM = 0.02 + 0.58 * mic.distance * mic.distance;
    const double proximity = (mic.type == 1 ? 9.0 : mic.type == 0 ? 6.0 : 3.5) / (1.0 + distanceM / 0.05);
    for (int b = 0; b <= size_ / 2; ++b) {
        const double f = std::max(5.0, b * sr_ / size_);
        const double r = f / s.resonanceHz, r2 = r * r;
        double db = 20.0 * std::log10(r2 / std::sqrt((1.0 - r2) * (1.0 - r2) + r2 / (s.resonanceQ * s.resonanceQ)) + 1e-6);
        db += bellDb(f, s.thumpHz, 1.2, s.thumpDb) + bellDb(f, s.bodyHz, 0.8, s.bodyDb);
        db += bellDb(f, s.presenceHz, s.presenceQ, s.presenceDb) + bellDb(f, s.secondHz, s.secondQ, s.secondDb * (1.0 - 0.5 * mic.position));
        for (const auto& p : ripple) db += bellDb(f, p.hz, p.q, p.db);
        const double edge = f / (s.rolloffHz * (1.0 - 0.28 * mic.position));
        db -= 10.0 * std::log10(1.0 + std::pow(edge, 8.0)); // 24 dB/oct
        if (s.hornDb > -100.0) {
            const double h = std::pow(f / s.hornHz, 4.0);
            db = 10.0 * std::log10(std::pow(10.0, db * 0.1) + std::pow(10.0, s.hornDb * 0.1) * h / (1.0 + h) / (1.0 + std::pow(f / 16000.0, 4.0)));
        }
        db += shelfDb(f, 1500.0, -7.0 * mic.position - 1.0);
        db += proximity * (1.0 - shelfDb(f, 160.0, 1.0));
        switch (mic.type) {
            case 0: db += bellDb(f, 5200.0, 1.1, 3.0) + bellDb(f, 300.0, 0.7, -1.0) - (1.0 - shelfDb(f, 70.0, 1.0)) * 4.0; break;
            case 1: db += shelfDb(f, 3800.0, -5.0) + bellDb(f, 220.0, 0.7, 1.0); break;
            case 3: db += bellDb(f, 90.0, 0.8, 1.5) + bellDb(f, 400.0, 0.8, -2.5) + bellDb(f, 3800.0, 0.9, 3.5); break;
            default: db += bellDb(f, 9000.0, 0.9, 3.0) + shelfDb(f, 6000.0, 1.5); break;
        }
        const float logMag = static_cast<float>(std::max(db, -90.0) * std::log(10.0) / 20.0);
        work_[static_cast<size_t>(b)] = { logMag, 0.0f };
        if (b > 0 && b < size_ / 2) work_[static_cast<size_t>(size_ - b)] = { logMag, 0.0f };
    }
    // Minimum phase through the folded real cepstrum.
    fft_.inverse(work_.data());
    const float norm = 1.0f / static_cast<float>(size_);
    for (int i = 0; i < size_; ++i) {
        const float fold = (i == 0 || i == size_ / 2) ? 1.0f : i < size_ / 2 ? 2.0f : 0.0f;
        work_[static_cast<size_t>(i)] = { work_[static_cast<size_t>(i)].real() * norm * fold, 0.0f };
    }
    fft_.forward(work_.data());
    for (auto& v : work_) v = std::exp(v);
    fft_.inverse(work_.data());
    for (int i = 0; i < length_; ++i) dry_[static_cast<size_t>(i)] = work_[static_cast<size_t>(i)].real() * norm;
    normalise(dry_, s.weightFromHz);
}

void CabDesigner::addRoom(const MicSetup& mic, int channel, std::vector<float>& ir) const {
    ir.assign(static_cast<size_t>(length_), 0.0f);
    std::copy(dry_.begin(), dry_.end(), ir.begin());
    if (mic.room > 0.0) {
        // Early reflections of a small treated room, darker with every bounce.
        unsigned rs = 977u + 31u * static_cast<unsigned>(channel);
        for (int tap = 0; tap < 48; ++tap) {
            const double t = 0.003 + 0.055 * (tap + unit(rs)) / 48.0;
            const double g = (unit(rs) > 0.5 ? 1.0 : -1.0) * 0.42 * mic.room * std::exp(-t / 0.022);
            const int d = static_cast<int>(t * sr_);
            const float damp = static_cast<float>(std::exp(-kTwoPi * (5200.0 - 3500.0 * tap / 48.0) / sr_));
            float z = 0.0f;
            for (int i = d; i < length_; ++i) {
                z += (1.0f - damp) * (dry_[static_cast<size_t>(i - d)] - z);
                ir[static_cast<size_t>(i)] += static_cast<float>(g) * z;
            }
        }
    }
    const int fade = length_ / 4;
    for (int i = 0; i < fade; ++i) {
        const float x = static_cast<float>(i) / static_cast<float>(fade);
        ir[static_cast<size_t>(length_ - 1 - i)] *= x * x * (3.0f - 2.0f * x);
    }
}

void CabDesigner::conform(const std::vector<float>& source, double sourceRate, std::vector<float>& ir, double weightFromHz) {
    ir.assign(static_cast<size_t>(length_), 0.0f);
    if (source.empty() || !(sourceRate > 0.0)) { if (length_ > 0) ir[0] = 1.0f; return; }
    float peak = 0.0f;
    for (float v : source) peak = std::max(peak, std::fabs(v));
    size_t start = 0;
    while (start < source.size() && std::fabs(source[start]) < 0.01f * peak) ++start;
    start = start > 4 ? start - 4 : 0;
    // Windowed-sinc resampling, band-limited to the lower of the two rates.
    const double step = sourceRate / sr_, cutoff = std::min(1.0, 1.0 / step);
    const int half = static_cast<int>(std::ceil(16.0 / cutoff));
    for (int i = 0; i < length_; ++i) {
        const double pos = static_cast<double>(start) + i * step;
        const auto centre = static_cast<long long>(std::floor(pos));
        if (centre - half > static_cast<long long>(source.size())) break;
        double acc = 0.0;
        for (long long j = centre - half + 1; j <= centre + half; ++j) {
            if (j < 0 || j >= static_cast<long long>(source.size())) continue;
            const double x = pos - static_cast<double>(j), w = 0.5 + 0.5 * std::cos(kPi * x / half);
            const double a = kPi * x * cutoff;
            acc += source[static_cast<size_t>(j)] * w * cutoff * (std::fabs(a) < 1e-9 ? 1.0 : std::sin(a) / a);
        }
        ir[static_cast<size_t>(i)] = static_cast<float>(acc);
    }
    const int fade = std::max(1, length_ / 16);
    for (int i = 0; i < fade; ++i) ir[static_cast<size_t>(length_ - 1 - i)] *= static_cast<float>(i) / static_cast<float>(fade);
    normalise(ir, weightFromHz);
}

} // namespace nightrig::amp

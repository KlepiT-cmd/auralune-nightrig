#include "nightrig/vocalfx/PitchEngine.h"
#include "nightrig/core/Platform.h"
#include <algorithm>
#include <cmath>

namespace nightrig::vocalfx {

// --- Scales -------------------------------------------------------------------
static constexpr std::array<unsigned, static_cast<size_t>(Scale::kCount)> kScales = { 0xFFFu, 0xAB5u, 0x5ADu, 0x9ADu }; // bit n = n semitones above the key
static bool inScale(int note, int key, Scale scale) noexcept { return ((kScales[static_cast<size_t>(scale)] >> (((note - key) % 12 + 12) % 12)) & 1u) != 0; }

int nearestNote(double note, int key, Scale scale) noexcept {
    const int middle = static_cast<int>(std::lround(note));
    int best = middle; double distance = 100.0;
    for (int n = middle - 2; n <= middle + 2; ++n)
        if (inScale(n, key, scale) && std::fabs(n - note) < distance) { best = n; distance = std::fabs(n - note); }
    return best;
}

int scaleInterval(int note, int steps, int key, Scale scale) noexcept {
    if (scale == Scale::Chromatic) {
        static constexpr int kFixed[] = { 0, 2, 4, 5, 7, 9, 11, 12 };
        const int size = kFixed[std::min(std::abs(steps), 7)];
        return steps >= 0 ? size : -(size == 4 ? 3 : size); // below: minor third
    }
    const int direction = steps >= 0 ? 1 : -1;
    int n = note;
    for (int left = std::abs(steps); left > 0;) { n += direction; if (inScale(n, key, scale)) --left; }
    return n - note;
}

// --- Memory -------------------------------------------------------------------
void VoiceMemory::prepare(int samples) {
    int size = 1024;
    while (size < samples) size *= 2;
    for (auto& d : data_) d.assign(static_cast<size_t>(size), 0.0f);
    mask_ = size - 1; end_ = 0;
}

void VoiceMemory::clear() noexcept {
    for (auto& d : data_) std::fill(d.begin(), d.end(), 0.0f);
    end_ = 0;
}

void VoiceMemory::push(double left, double right, double mono) noexcept {
    const auto i = static_cast<size_t>(end_ & mask_);
    data_[0][i] = static_cast<float>(left); data_[1][i] = static_cast<float>(right);
    data_[kMono][i] = static_cast<float>(mono);
    ++end_;
}

double VoiceMemory::read(int channel, std::int64_t i, const std::array<double, 6>& w) const noexcept {
    const auto& d = data_[static_cast<size_t>(channel)];
    double sum = 0.0;
    for (int k = 0; k < 6; ++k) sum += w[static_cast<size_t>(k)] * static_cast<double>(d[static_cast<size_t>((i + k - 2) & mask_)]);
    return sum;
}

std::array<double, 6> VoiceMemory::interpolation(double f) noexcept { // Lagrange, points -2 .. 3
    const double a = f + 2.0, b = f + 1.0, c = f, d = f - 1.0, e = f - 2.0, g = f - 3.0;
    return { -b * c * d * e * g / 120.0, a * c * d * e * g / 24.0, -a * b * d * e * g / 12.0, a * b * c * e * g / 12.0, -a * b * c * d * g / 24.0, a * b * c * d * e / 120.0 };
}

// --- Tracker --------------------------------------------------------------------
void PitchTracker::prepare(double sampleRate) {
    sr_ = sampleRate;
    decimate_ = std::max(1, static_cast<int>(sr_ / 14000.0));
    slowRate_ = sr_ / decimate_;
    hop_ = static_cast<int>(slowRate_ * 0.004);
    window_ = static_cast<int>(slowRate_ * 0.016) & ~7;
    shortest_ = static_cast<int>(slowRate_ / 1100.0);
    longest_ = static_cast<int>(slowRate_ / 65.0) + 1;
    length_ = window_ + longest_ + 2;
    slow_.assign(static_cast<size_t>(2 * length_), 0.0f);
    match_.assign(static_cast<size_t>(longest_ + 2), 0.0f);
    for (int k = 0; k < 2; ++k) low_[static_cast<size_t>(k)].setCoeffs(designBiquad(FilterType::HighCut, 1800.0, butterworthQ(2, k), 0.0, sr_));
    high_.setCoeffs(designBiquad(FilterType::LowCut, 55.0, 0.7071, 0.0, sr_));
    powerRate_ = 1.0 - std::exp(-1.0 / (0.008 * sr_));
    reset();
}

void PitchTracker::reset() noexcept {
    for (auto& f : low_) f.reset();
    high_.reset();
    std::fill(slow_.begin(), slow_.end(), 0.0f);
    phase_ = sinceListen_ = write_ = missed_ = newest_ = known_ = lofty_ = 0;
    silent_ = 100;
    fullPower_ = lowPower_ = candidate_ = last_ = reach_ = usual_ = 0.0;
    history_.fill({});
}

void PitchTracker::push(double mono, std::int64_t index, const Settings& s) noexcept {
    const double x = low_[1].process(low_[0].process(high_.process(static_cast<float>(mono))));
    fullPower_ += powerRate_ * (mono * mono - fullPower_);
    lowPower_ += powerRate_ * (x * x - lowPower_);
    if (++phase_ < decimate_) return;
    phase_ = 0;
    slow_[static_cast<size_t>(write_)] = slow_[static_cast<size_t>(write_ + length_)] = static_cast<float>(x);
    if (++write_ == length_) write_ = 0;
    if (++sinceListen_ < hop_) return;
    sinceListen_ = 0;
    listen(index, s);
}

// match_: how well the newest window matches itself some samples earlier, 1 = exactly (normalised square difference).
double PitchTracker::measure() noexcept {
    const float* const newest = slow_.data() + write_ + length_ - window_;
    double own = 0.0;
    for (int i = 0; i < window_; ++i) own += static_cast<double>(newest[i]) * newest[i];
    double other = own;
    match_[0] = 1.0f;
    for (int lag = 1; lag <= longest_ + 1; ++lag) {
        const float* const earlier = newest - lag;
        other += static_cast<double>(earlier[0]) * earlier[0] - static_cast<double>(earlier[window_]) * earlier[window_];
        std::array<float, 8> lanes{};
        for (int i = 0; i < window_; i += 8) for (int k = 0; k < 8; ++k) lanes[static_cast<size_t>(k)] += newest[i + k] * earlier[i + k];
        double sum = 0.0; for (float v : lanes) sum += static_cast<double>(v);
        match_[static_cast<size_t>(lag)] = static_cast<float>(2.0 * sum / (own + std::max(0.0, other) + 1e-12));
    }
    const auto peakAt = [this](int lag, double& height) { // parabola through three points
        const double a = match_[static_cast<size_t>(lag - 1)], b = match_[static_cast<size_t>(lag)], c = match_[static_cast<size_t>(lag + 1)];
        const double bend = a - 2.0 * b + c, shift = bend < -1e-9 ? std::clamp(0.5 * (a - c) / bend, -0.5, 0.5) : 0.0;
        height = b - 0.25 * (a - c) * shift;
        return lag + shift;
    };
    // The highest point of every hump after the first dip; the first one that is nearly as high as the best wins.
    // Nearly: a strong second harmonic makes half the period look good, but never quite as good as the whole.
    std::array<std::pair<double, double>, 24> humps; // lag, height
    size_t count = 0;
    int lag = 1;
    while (lag <= longest_ && match_[static_cast<size_t>(lag)] > 0.0f) ++lag;
    while (lag <= longest_ && count < humps.size()) {
        while (lag <= longest_ && match_[static_cast<size_t>(lag)] <= 0.0f) ++lag;
        int top = lag;
        const int from = lag;
        while (lag <= longest_ && match_[static_cast<size_t>(lag)] > 0.0f) { if (match_[static_cast<size_t>(lag)] > match_[static_cast<size_t>(top)]) top = lag; ++lag; }
        if (from > longest_ || top < shortest_ || top > longest_ || top < 2 || match_[static_cast<size_t>(top + 1)] > match_[static_cast<size_t>(top)]) continue;
        double height = 0.0; const double at = peakAt(top, height);
        humps[count++] = { at, height };
    }
    double best = 0.0;
    for (size_t i = 0; i < count; ++i) best = std::max(best, humps[i].second);
    if (best < (last_ > 0.0 ? 0.55 : 0.70)) return 0.0;
    double found = 0.0;
    reach_ = 0.0;
    // Stay with the last period, unless a shorter one fits as well as anything: then the last one was its double.
    for (size_t i = 0; i < count && last_ > 0.0; ++i) {
        const double misfit = 1.0 - humps[i].second;
        if (misfit < 0.05 + 1.5 * (1.0 - best) && std::fabs(humps[i].first / last_ - 1.0) < 0.12) { found = humps[i].first; break; }
        if (misfit < 0.004 + 1.1 * (1.0 - best)) break;
    }
    for (size_t i = 0; i < count && found <= 0.0; ++i) if (1.0 - humps[i].second < 0.025 + 1.5 * (1.0 - best)) found = humps[i].first;
    // Short periods: measure over several of them for a finer reading.
    for (int k = 2; k <= 4; ++k) {
        const int guess = static_cast<int>(std::lround(k * found));
        if (guess > longest_ - 1 || k * found > slowRate_ * 0.009) break;
        int top = guess;
        for (int j = guess - 1; j <= guess + 1; ++j) if (match_[static_cast<size_t>(j)] > match_[static_cast<size_t>(top)]) top = j;
        double height = 0.0; const double at = peakAt(top, height) / k;
        if (height < 0.8 || std::fabs(at / found - 1.0) > 0.04) break;
        found = at;
        reach_ = k * at;
    }
    reach_ = std::max(reach_, found);
    return found;
}

void PitchTracker::listen(std::int64_t index, const Settings& s) noexcept {
    const bool audible = lowPower_ > 1e-7 && lowPower_ > 0.03 * fullPower_; // sibilants have next to nothing below 1.8 kHz
    double period = audible ? measure() : 0.0;
    // An h or the end of a consonant can ring like a very high note. Far above the usual pitch only a note that lasts is believed.
    const bool lofty = period > 0.0 && known_ * hop_ > 0.5 * slowRate_ && period < 0.4 * usual_;
    lofty_ = lofty ? lofty_ + 1 : 0;
    if (lofty && lofty_ * hop_ < 0.1 * slowRate_) period = 0.0;
    if (period > 0.0) { // a voice starts, or leaps, when two readings agree: single ones err at the edges of consonants
        const bool follows = last_ > 0.0 && std::fabs(period / last_ - 1.0) < 0.25, agrees = candidate_ > 0.0 && std::fabs(period / candidate_ - 1.0) < 0.15;
        candidate_ = period;
        if (follows || agrees) missed_ = 0; else period = last_;
    } else {
        candidate_ = 0.0;
        if (last_ > 0.0 && audible && ++missed_ <= 2) period = last_; // bridge a short stumble
    }

    const Reading before = latest();
    Reading now = before;
    now.period = period * decimate_;
    if (period > 0.0) {
        now.note = 69.0 + 12.0 * std::log2(sr_ / now.period / 440.0);
        const int nearest = nearestNote(now.note, s.key, s.scale);
        const bool keeps = last_ > 0.0 && inScale(before.target, s.key, s.scale) && std::fabs(now.note - before.target) < std::fabs(now.note - nearest) + 0.2;
        now.target = keeps ? before.target : nearest;
        const double want = s.amount * (now.target - now.note);
        const double rate = s.glideSeconds > 1e-4 ? 1.0 - std::exp(-hop_ / (slowRate_ * s.glideSeconds)) : 1.0;
        const double from = silent_ > 15 ? 0.0 : before.correction; // after a pause every phrase starts as sung
        now.correction = from + rate * (want - from);
        silent_ = 0;
        if (known_ == 0 || period < 0.4 * usual_) { usual_ = period; known_ = 0; }
        usual_ += (period < usual_ ? 0.1 : 0.002) * (period - usual_); // up at once, down within two seconds
        ++known_;
    } else {
        ++silent_;
    }
    newest_ = (newest_ + 1) % kHistory;
    const double span = window_ + (period > 0.0 ? reach_ : 0.25 * longest_);
    history_[static_cast<size_t>(newest_)] = { static_cast<double>(index) - 0.5 * span * decimate_, now };
    last_ = period;
}

PitchTracker::Reading PitchTracker::at(double index) const noexcept {
    int i = newest_;
    if (index >= history_[static_cast<size_t>(i)].centre) return history_[static_cast<size_t>(i)].reading;
    for (int k = 1; k < kHistory; ++k) {
        const int j = (newest_ - k + kHistory) % kHistory;
        const auto &older = history_[static_cast<size_t>(j)], &newer = history_[static_cast<size_t>(i)];
        if (index >= older.centre) {
            const double span = newer.centre - older.centre, t = span > 0.0 ? (index - older.centre) / span : 1.0;
            Reading r = t < 0.5 ? older.reading : newer.reading;
            if (older.reading.voiced() && newer.reading.voiced() && std::fabs(older.reading.note - newer.reading.note) < 3.0) {
                r.period = older.reading.period + t * (newer.reading.period - older.reading.period);
                r.note = older.reading.note + t * (newer.reading.note - older.reading.note);
                r.correction = older.reading.correction + t * (newer.reading.correction - older.reading.correction);
            }
            return r;
        }
        i = j;
    }
    return history_[static_cast<size_t>(i)].reading;
}

// --- Head -----------------------------------------------------------------------
void PitchHead::reset() noexcept {
    grains_.fill({});
    next_ = source_ = period_ = 0.0;
    voiced_ = false; fresh_ = true;
}

/** Centre of the strongest pulse within half a period. */
double PitchHead::loudestNear(const VoiceMemory& m, double at, double period) noexcept {
    const int half = static_cast<int>(0.5 * period), step = std::max(1, half / 40), width = std::max(1, static_cast<int>(0.08 * period));
    double best = -1.0, found = at;
    for (int k = -half; k < half; k += step) {
        const auto c = static_cast<std::int64_t>(at) + k;
        if (c + width >= m.end()) break;
        double e = 0.0;
        for (int j = -width; j <= width; j += step) e += static_cast<double>(m.mono(c + j)) * m.mono(c + j);
        if (e > best) { best = e; found = static_cast<double>(c); }
    }
    return found;
}

/** Moves a grain centre so that its surroundings match those of the previous one: the pulses stay in phase. */
double PitchHead::align(const VoiceMemory& m, double previous, double at, double period) noexcept {
    constexpr int kPoints = 48;
    const double step = std::max(1.0, period / kPoints);
    const int points = static_cast<int>(period / step), reach = std::max(2, static_cast<int>(0.12 * period / step));
    const double ahead = std::min(0.5 * period, static_cast<double>(m.end() - 2) - at - reach * step);
    std::array<double, 32> score{};
    // Rounded, not floored: the middle point is zero up to rounding errors, and flooring would make it 0 or -1 by chance.
    const auto offset = [&](int i) { return static_cast<std::int64_t>(std::llround(ahead - i * step)); };
    const auto from = static_cast<std::int64_t>(std::llround(previous)), to = static_cast<std::int64_t>(std::llround(at));
    int best = 0;
    for (int k = -reach; k <= reach; ++k) {
        const auto shift = static_cast<std::int64_t>(std::llround(k * step));
        double both = 0.0, own = 1e-12;
        for (int i = 0; i < points; ++i) {
            const double a = m.mono(from + offset(i)), b = m.mono(to + shift + offset(i));
            both += a * b; own += b * b;
        }
        score[static_cast<size_t>(k + reach)] = both / std::sqrt(own);
        if (score[static_cast<size_t>(k + reach)] > score[static_cast<size_t>(best + reach)] || k == -reach) best = k;
    }
    double fine = 0.0;
    if (best > -reach && best < reach) {
        const double a = score[static_cast<size_t>(best + reach - 1)], b = score[static_cast<size_t>(best + reach)], c = score[static_cast<size_t>(best + reach + 1)];
        const double bend = a - 2.0 * b + c;
        if (bend < -1e-12) fine = std::clamp(0.5 * (a - c) / bend, -0.5, 0.5);
    }
    const double slip = (at - static_cast<double>(to)) - (previous - static_cast<double>(from)); // the comparison used whole samples
    return at - slip + (best + fine) * step;
}

void PitchHead::start(const VoiceMemory& m, const PitchTracker& tracker, double now, const Settings& s, double sampleRate) noexcept {
    const auto r = tracker.at(next_);
    const double period = r.voiced() ? r.period : 0.005 * sampleRate;
    double source = next_, shift = 0.0;
    if (r.voiced()) {
        if (!voiced_) { // the voice starts: put a pulse where it was sung, so an unshifted voice comes out as it went in
            source = loudestNear(m, next_, period);
            // With a low formant the last unvoiced grain can lie well ahead: the pulse has to follow it, or the handover had no length.
            double earliest = now + 0.25 * period;
            for (const auto& g : grains_) if (g.active) earliest = std::max(earliest, g.out + 0.1 * period);
            while (source < earliest) source += period;
            for (auto& g : grains_) if (g.active && g.out >= now - 1.0) g.right = source - g.out; // the last grain hands over to this one
            next_ = source;
            period_ = (next_ - now) * std::clamp(s.formant, 0.5, 2.0);
        } else {
            const double periods = std::round((next_ - source_) / period);
            source = periods < 1.0 ? source_ : align(m, source_, source_ + periods * period, period);
            if (std::fabs(source - next_) > period) source = next_;
        }
        shift = s.shift + (s.correct ? r.correction : 0.0) + (s.steps != 0 ? scaleInterval(r.target, s.steps, s.key, s.scale) : 0);
    }
    const double ratio = std::clamp(std::exp2(shift / 12.0), 0.25, 4.0), speed = std::clamp(s.formant, 0.5, 2.0);
    Grain* slot = &grains_[0];
    for (auto& g : grains_) if (!g.active) { slot = &g; break; }
    slot->out = next_;
    slot->source = source;
    slot->left = std::max(1.0, std::min(period_, (next_ - now) * speed)) / speed;
    slot->right = period / speed;
    slot->speed = speed;
    slot->gain = std::sqrt(speed / ratio); // as loud as before: pulses come more often, each one is shorter
    const double lag = source - next_, whole = std::floor(lag);
    slot->offset = static_cast<std::int64_t>(whole);
    slot->weights = VoiceMemory::interpolation(lag - whole);
    slot->active = true;
    source_ = source; period_ = period; voiced_ = r.voiced();
    next_ += period / ratio;
    if (r.voiced()) next_ += 0.3 * std::max(0.0, 1.0 - std::fabs(shift) / 0.1) * std::clamp(source - slot->out, -0.02 * period, 0.02 * period); // and stays there
}

void PitchHead::process(const VoiceMemory& m, const PitchTracker& tracker, int n, int delay, const Settings& s, double sampleRate, double* const* out, int channels) noexcept {
    for (int i = 0; i < n; ++i) {
        const std::int64_t position = m.end() - n + i - delay;
        const auto now = static_cast<double>(position);
        if (fresh_) { fresh_ = false; next_ = now; period_ = 0.005 * sampleRate; }
        while (next_ - period_ / std::clamp(s.formant, 0.5, 2.0) <= now) start(m, tracker, now, s, sampleRate);
        for (int c = 0; c < channels; ++c) out[c][i] = 0.0;
        for (auto& g : grains_) {
            if (!g.active) continue;
            const double u = now - g.out;
            const double t = u < 0.0 ? 1.0 + u / g.left : 1.0 - u / g.right;
            if (t <= 0.0) { if (u > 0.0) g.active = false; continue; }
            const double w = g.gain * t * t * (3.0 - 2.0 * t);
            // Without a change of formant, output and source advance together and the fraction never changes.
            auto index = position + g.offset;
            if (g.speed < 1.0 || g.speed > 1.0) {
                const double at = g.source + g.speed * u, whole = std::floor(at);
                index = static_cast<std::int64_t>(whole);
                g.weights = VoiceMemory::interpolation(at - whole);
            }
            for (int c = 0; c < channels; ++c) out[c][i] += w * m.read(channels == 1 ? VoiceMemory::kMono : c, index, g.weights);
        }
    }
}

} // namespace nightrig::vocalfx

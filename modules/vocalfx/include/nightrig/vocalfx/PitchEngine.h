// Follows the pitch of one voice, decides which note it should be, and re-sings it at another pitch
// with its formants kept or moved. See docs/dsp/nightrig-vocalfx.md.
#pragma once
#include "nightrig/core/Biquad.h"
#include <array>
#include <cstdint>
#include <vector>

namespace nightrig::vocalfx {

enum class Scale : int { Chromatic = 0, Major, Minor, HarmonicMinor, kCount };

/** The note of the scale nearest to a (fractional) MIDI note. */
int nearestNote(double note, int key, Scale scale) noexcept;
/** Semitones from a note of the scale to the one `steps` scale steps away (7 = octave).
    The chromatic scale has no steps; there the usual fixed intervals are used. */
int scaleInterval(int note, int steps, int key, Scale scale) noexcept;

/** The last stretch of the voice, addressed by absolute sample number. */
class VoiceMemory {
public:
    void prepare(int samples);
    void clear() noexcept;
    void push(double left, double right, double mono) noexcept;
    std::int64_t end() const noexcept { return end_; }                 // number of samples pushed
    float mono(std::int64_t i) const noexcept { return data_[kMono][static_cast<size_t>(i & mask_)]; }
    static constexpr int kMono = 2; // as a channel to read: what the tracker hears
    /** Six-point interpolation around sample i; weights from interpolation(). */
    double read(int channel, std::int64_t i, const std::array<double, 6>& w) const noexcept;
    static std::array<double, 6> interpolation(double fraction) noexcept;
private:
    std::array<std::vector<float>, 3> data_; // left, right, mono
    std::int64_t mask_ = 0, end_ = 0;
};

/** Pitch of a single voice between 65 and 1100 Hz, one reading about every 4 ms. */
class PitchTracker {
public:
    struct Settings { int key = 0; Scale scale = Scale::Chromatic; double amount = 1.0, glideSeconds = 0.0; }; // how the correction is made
    struct Reading {
        double period = 0.0;      // samples; 0 = no pitch (consonant, breath, silence)
        double note = 60.0;       // sung pitch as a MIDI note
        double correction = 0.0;  // semitones towards the target
        int target = 60;          // nearest note of the scale
        bool voiced() const noexcept { return period > 0.0; }
    };
    void prepare(double sampleRate);
    void reset() noexcept;
    void push(double mono, std::int64_t index, const Settings& s) noexcept;
    /** What was sung at this sample; the newest reading if it is not known yet. */
    Reading at(double index) const noexcept;
    const Reading& latest() const noexcept { return history_[static_cast<size_t>(newest_)].reading; }
private:
    struct Entry { double centre = 0.0; Reading reading; };
    static constexpr int kHistory = 64;
    void listen(std::int64_t index, const Settings& s) noexcept;
    double measure() noexcept;               // period in slow samples, 0 = none
    double sr_ = 48000.0, slowRate_ = 16000.0;
    int decimate_ = 3, phase_ = 0, hop_ = 64, sinceListen_ = 0, window_ = 0, shortest_ = 0, longest_ = 0, length_ = 0, write_ = 0;
    std::array<Biquad, 2> low_;
    Biquad high_;
    std::vector<float> slow_, match_;        // slow_: ring written twice, so the last length_ samples are contiguous
    double fullPower_ = 0.0, lowPower_ = 0.0, powerRate_ = 0.0;
    double candidate_ = 0.0, last_ = 0.0;    // periods in slow samples
    double reach_ = 0.0;                     // how far back the last measurement looked
    double usual_ = 0.0;                     // period this voice mostly has, in slow samples
    int missed_ = 0, silent_ = 0, known_ = 0, lofty_ = 0; // readings: bridged, without pitch, behind usual_, far above it
    std::array<Entry, kHistory> history_{};
    int newest_ = 0;
};

/** Sings the voice again: takes grains of two periods from the memory and lays them down at the new pitch.
    With no shift the grains add up to the original. Consonants pass at their own pitch. */
class PitchHead {
public:
    struct Settings {
        double shift = 0.0;      // semitones
        double formant = 1.0;    // size of the vocal tract: 2 = an octave up
        int steps = 0;           // scale steps, for harmonies
        bool correct = true;     // follow the correction of the tracker
        int key = 0; Scale scale = Scale::Chromatic;
    };
    /** Shortest delay() that leaves the grains of a low voice complete. */
    static constexpr double kDelaySeconds = 0.020;
    void reset() noexcept;
    /** Writes the voice of `delay` samples ago to out for the last n samples pushed. */
    void process(const VoiceMemory& memory, const PitchTracker& tracker, int n, int delay, const Settings& s, double sampleRate, double* const* out, int channels) noexcept;
private:
    struct Grain { double out = 0.0, source = 0.0, left = 1.0, right = 1.0, speed = 1.0, gain = 0.0; std::array<double, 6> weights{}; std::int64_t offset = 0; bool active = false; };
    static constexpr int kGrains = 24;
    void start(const VoiceMemory& memory, const PitchTracker& tracker, double now, const Settings& s, double sampleRate) noexcept;
    static double loudestNear(const VoiceMemory& memory, double at, double period) noexcept;
    static double align(const VoiceMemory& memory, double previous, double at, double period) noexcept;
    std::array<Grain, kGrains> grains_{};
    double next_ = 0.0, source_ = 0.0, period_ = 0.0;
    bool voiced_ = false, fresh_ = true;
};

} // namespace nightrig::vocalfx

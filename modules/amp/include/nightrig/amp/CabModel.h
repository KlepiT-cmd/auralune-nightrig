// Speaker cabinet and microphone responses, synthesised by the project from a
// parametric description (CLAUDE.md §2.2: no recorded or third-party IRs).
#pragma once
#include "nightrig/core/FFT.h"
#include <complex>
#include <vector>

namespace nightrig::amp {

constexpr int kNumCabs = 7;   // synthesised cabinets; the parameter adds "Matched" before and "User IR" after

struct CabSpec {
    const char* name;
    double resonanceHz, resonanceQ;   // box + cone resonance (high-pass corner)
    double thumpHz, thumpDb;          // closed-back bump or open-back dip
    double bodyHz, bodyDb;            // low-mid character
    double presenceHz, presenceDb, presenceQ; // cone breakup
    double secondHz, secondDb, secondQ;
    double rolloffHz;                 // cone roll-off, 24 dB/oct
    double cone;                      // depth of the fine breakup ripple (dB)
    unsigned seed;                    // ripple pattern of this speaker
    double hornDb = -200.0, hornHz = 3500.0; // tweeter above hornHz, relative to the woofer
    double weightFromHz = 90.0;       // lower end of the band used for equal loudness
};
const CabSpec& cabSpec(int index) noexcept;

struct MicSetup {
    int type = 0;            // 0 dynamic, 1 ribbon, 2 condenser, 3 large dynamic (full lows, for bass)
    double position = 0.3;   // 0 centre of the dust cap .. 1 cone edge
    double distance = 0.1;   // 0 touching the grille .. 1 about 60 cm
    double room = 0.0;       // 0..1
};

/** Designs impulse responses off the audio thread. prepare() allocates. */
class CabDesigner {
public:
    void prepare(double sampleRate, int irLength);
    int length() const noexcept { return length_; }
    /** Minimum-phase cabinet IR plus early room reflections. channel 0/1 differ in the room only. */
    void design(const CabSpec& cab, const MicSetup& mic, int channel, std::vector<float>& ir);
    void design(int cab, const MicSetup& mic, int channel, std::vector<float>& ir) { design(cabSpec(cab), mic, channel, ir); }
    /** The two halves of design(): the cabinet is the costly part and the same for both channels. */
    void designDry(const CabSpec& cab, const MicSetup& mic);
    void addRoom(const MicSetup& mic, int channel, std::vector<float>& ir) const; // after designDry()
    /** Resample, trim leading silence, normalise and fade a user IR to length(). */
    void conform(const std::vector<float>& source, double sourceRate, std::vector<float>& ir, double weightFromHz = 90.0);
private:
    void normalise(std::vector<float>& ir, double fromHz);
    double sr_ = 48000.0;
    int length_ = 0, size_ = 0;
    FFT fft_;
    std::vector<std::complex<float>> work_;
    std::vector<float> dry_;
};

} // namespace nightrig::amp

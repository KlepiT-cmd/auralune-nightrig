// Circuit description of one amplifier head, as data. See docs/dsp/nightrig-amp.md.
#pragma once
#include "nightrig/core/Biquad.h"
#include <array>
#include <cstddef>

namespace nightrig::amp {

constexpr int kNumHeads = 8;
constexpr int kMaxModes = 3;
constexpr int kMaxTriodes = 6;
constexpr int kMaxBands = 5;

/** Front panel knobs. The order matches the consecutive parameters. */
enum Knob : int { Gain = 0, Gain2, Bass, Mid, Treble, Presence, Depth, Master, Cut, kNumKnobs };

/** Voltage divider in front of a triode: a volume pot or a fixed attenuator. */
struct Divider {
    int knob = -1;               // Knob index, or -1 for a fixed divider
    double source = 0.0;         // driving impedance (ohm); 0 = no divider, direct connection
    double pot = 1.0e6;          // total resistance
    double fixed = 1.0;          // position when knob < 0
    double brightCap = 0.0;      // across the upper leg (F)
    double loadCap = 120e-12;    // Miller and wiring capacitance (F)
    bool brightSwitched = false; // the bright switch enables brightCap
};

/** One common-cathode triode, in volts at its grid. */
struct Triode {
    Divider in;
    double gain = 0.0;           // small-signal gain; 0 = unused slot
    double gridLimit = 1.8;      // positive swing where grid current starts
    double cutoff = 1.8;         // negative swing where the tube cuts off
    double coupling = 10.0;      // output coupling high-pass (Hz)
    double cathodeHz = 0.0, cathodeDb = 0.0; // partially bypassed cathode: low shelf
    bool solid = false;          // transistor or op-amp stage: no grid current, no bias shift
};

/** Treble/bass/mid stack component values. treblePot == 0 means none. */
struct ToneStack {
    double slope = 0.0, trebleCap = 0.0, bassCap = 0.0, midCap = 0.0;
    double treblePot = 0.0, bassPot = 0.0, midPot = 0.0;
    double midFixed = 0.0;       // used instead of a mid pot
    double source = 1.3e3;       // cathode follower, or a plate (~38k)
};

struct PowerAmp {
    double driverGain = 20.0;    // phase inverter
    double driverLimit = 45.0;   // its output swing (V)
    double tubeBias = 36.0;      // grid drive to clipping (V)
    double classA = 0.3;         // 1 = both tubes conduct for most of the cycle
    double crossover = 0.05;     // amount of crossover notch
    double sag = 0.15;           // supply droop at full output
    double feedbackDb = 6.0;     // negative feedback; 0 = none
    double presenceHz = 2000.0, depthHz = 90.0;
    double transformerLow = 45.0, transformerHigh = 9000.0;
    bool solid = false;          // transistor output: no crossover notch, no bias shift, stiff supply
};

/** One knob of an active or inductor tone control, in the place of the tone stack; 5 = flat. */
struct ToneBand {
    int knob = -1;               // Knob index, or -1 = unused
    FilterType type = FilterType::Bell;
    double hz = 1000.0, q = 0.7;
    double boostDb = 12.0, cutDb = 12.0;     // at 10 and at 0
    int sweepKnob = -1;          // moves the centre from hz to sweepHz
    double sweepHz = 0.0;
};

/** What a panel switch adds. */
struct SwitchBand {
    FilterType type = FilterType::Bell;
    double hz = 1000.0, q = 0.7, db = 0.0;   // db 0 = unused
    int before = -1;             // in front of this triode; -1 = with the tone controls
};

struct ModeModel {
    const char* name = nullptr;
    std::array<Triode, kMaxTriodes> triodes{};
    int toneAfter = 0;           // tone stack follows this triode
    bool jumpered = false;       // second volume (Gain2) in parallel with the first
    bool tweedTone = false;      // single tone knob (Treble) around the volume
    double makeup = 1.0;         // attenuation in front of the phase inverter
    double trimDb = 0.0;         // loudness calibration at the default panel
    int blendFrom = -1, blendTo = -1; // Gain2 mixes the output of blendFrom (0) with that of blendTo (10)
    double blendGain = 1.0;      // of the blendFrom side; its sign keeps both in phase
};

struct HeadModel {
    const char* archetype;                           // generic, owner-approved name
    std::array<const char*, kNumKnobs> labels;       // nullptr = this amp has no such knob
    std::array<float, kNumKnobs> defaults;           // sensible starting panel, 0..10
    const char* brightLabel;                         // nullptr = no bright switch
    ToneStack tone;
    PowerAmp power;
    int cabinet;                                     // matching cabinet (CabModel index)
    int startMode;                                   // channel to show first
    std::array<ModeModel, kMaxModes> modes;
    std::array<ToneBand, kMaxBands> bands{};
    SwitchBand brightBand{};                         // for amps whose bright switch is a filter
    const char* deepLabel = nullptr;                 // second switch
    std::array<SwitchBand, 2> deepBands{};
    bool cutIsLowpass = true;                        // false: Cut only sweeps a ToneBand
    int numModes() const noexcept { int n = 0; while (n < kMaxModes && modes[static_cast<std::size_t>(n)].name) ++n; return n; }
};

const std::array<HeadModel, kNumHeads>& headModels() noexcept;

} // namespace nightrig::amp

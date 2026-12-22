// Component values come from the publicly documented circuits of each amplifier
// family; stage gains and limits are textbook 12AX7/12AY7 operating points for
// those values. Where a circuit is not public (Boutique High-Gain, parts of the
// two modern heads) the topology follows the published stage count and controls
// and the values are typical for the family. docs/dsp/nightrig-amp.md says which.
#include "nightrig/amp/HeadModel.h"

namespace nightrig::amp {

namespace {

constexpr double k = 1e3, M = 1e6, pF = 1e-12, nF = 1e-9;

// --- triodes (100k plate load) ---------------------------------------------
constexpr Triode warm(Divider d, double hp = 8.0)       { return { d, 58.0, 1.6, 2.0, hp }; }              // 820R..1.5k, bypassed
constexpr Triode bright(Divider d, double hp = 8.0)     { return { d, 55.0, 2.2, 1.7, hp, 130.0, -5.5 }; } // 2.7k / 0.68uF
constexpr Triode unbypassed(Divider d, double hp = 8.0) { return { d, 34.0, 3.2, 3.0, hp }; }              // 1.5k, no cap
constexpr Triode cold10k(Divider d, double hp = 8.0)    { return { d, 8.5, 18.0, 3.5, hp }; }
constexpr Triode cold39k(Divider d, double hp = 8.0)    { return { d, 2.5, 50.0, 4.0, hp }; }
constexpr Triode lowMu(Divider d, double hp = 5.0)      { return { d, 30.0, 2.2, 3.2, hp }; }              // 12AY7

constexpr Divider direct() { return {}; }
constexpr Divider volume(int knob, double pot, double cap, bool sw = false) { return { knob, 40.0 * k, pot, 1.0, cap, 120.0 * pF, sw }; }
constexpr Divider fixed(double total, double pos, double cap = 0.0)         { return { -1, 40.0 * k, total, pos, cap, 120.0 * pF, false }; }

const std::array<HeadModel, kNumHeads> kHeads { {
    // ---------------------------------------------------------------- 1957
    { "American Tweed 57",
      { "Instrument Vol", "Mic Vol", nullptr, nullptr, "Tone", nullptr, nullptr, nullptr, nullptr },
      { 5.0f, 2.0f, 5.0f, 5.0f, 6.0f, 5.0f, 5.0f, 5.0f, 0.0f }, nullptr,
      {},
      { 1.0, 50.0, 17.0, 0.75, 0.0, 0.30, 0.0, 2000.0, 90.0, 60.0, 7000.0 }, 0, 0,
      { { { "Normal", { lowMu(direct()), warm(volume(Gain, 1.0 * M, 0.0)) }, 0, true, true, 1.0, -13.4 } } } },
    // ---------------------------------------------------------------- 1965
    { "American Clean 65",
      { "Volume", nullptr, "Bass", "Middle", "Treble", nullptr, nullptr, nullptr, nullptr },
      { 4.0f, 0.0f, 4.0f, 5.0f, 5.5f, 5.0f, 5.0f, 5.0f, 0.0f }, "Bright",
      { 100.0 * k, 250.0 * pF, 100.0 * nF, 47.0 * nF, 250.0 * k, 250.0 * k, 10.0 * k, 0.0, 38.0 * k },
      { 20.0, 60.0, 50.0, 0.20, 0.06, 0.08, 10.0, 2500.0, 80.0, 35.0, 12000.0 }, 1, 0,
      { { { "Normal", { warm(direct()), warm(volume(Gain, 1.0 * M, 120.0 * pF, true)), warm(fixed(3.5 * M, 0.063, 10.0 * pF)) },
            0, false, false, 0.15, -2.4 } } } },
    // ---------------------------------------------------------------- 1963
    { "British Chime 63",
      { "Volume", nullptr, "Bass", nullptr, "Treble", nullptr, nullptr, nullptr, "Cut" },
      { 4.0f, 0.0f, 5.0f, 5.0f, 4.5f, 5.0f, 5.0f, 5.0f, 4.0f }, nullptr,
      { 100.0 * k, 50.0 * pF, 22.0 * nF, 22.0 * nF, 1.0 * M, 1.0 * M, 0.0, 10.0 * k },
      { 14.0, 40.0, 10.0, 0.95, 0.0, 0.18, 0.0, 2000.0, 90.0, 60.0, 11000.0 }, 2, 0,
      { { { "Top Boost", { warm(direct(), 60.0), unbypassed(volume(Gain, 500.0 * k, 100.0 * pF)) }, 1, false, false, 0.7, -17.8 } } } },
    // ---------------------------------------------------------------- 1968
    { "British Crunch 68",
      { "Loudness I", "Loudness II", "Bass", "Middle", "Treble", "Presence", nullptr, nullptr, nullptr },
      { 6.0f, 4.0f, 4.0f, 6.0f, 6.0f, 5.0f, 5.0f, 5.0f, 0.0f }, nullptr,
      { 33.0 * k, 500.0 * pF, 22.0 * nF, 22.0 * nF, 250.0 * k, 1.0 * M, 25.0 * k, 0.0 },
      { 20.0, 60.0, 36.0, 0.25, 0.05, 0.16, 6.0, 1800.0, 90.0, 45.0, 10000.0 }, 3, 0,
      { { { "Jumpered", { bright(direct(), 60.0), warm(volume(Gain, 1.0 * M, 5.0 * nF)) }, 1, true, false, 1.0, -14.2 } } } },
    // ---------------------------------------------------------------- 1985
    { "British Hot-Rod 85",
      { "Pre-Amp Vol", nullptr, "Bass", "Middle", "Treble", "Presence", nullptr, "Master", nullptr },
      { 7.0f, 0.0f, 5.0f, 6.0f, 6.0f, 5.0f, 5.0f, 5.0f, 0.0f }, nullptr,
      { 33.0 * k, 470.0 * pF, 22.0 * nF, 22.0 * nF, 220.0 * k, 1.0 * M, 22.0 * k, 0.0 },
      { 20.0, 60.0, 36.0, 0.25, 0.05, 0.12, 6.0, 1800.0, 90.0, 45.0, 10000.0 }, 4, 0,
      { { { "High Input", { bright(direct(), 15.0), cold10k(volume(Gain, 1.0 * M, 1.0 * nF)), warm(fixed(940.0 * k, 0.5, 470.0 * pF)) },
            2, false, false, 1.0, -11.3 },
          { "Low Input", { cold10k(volume(Gain, 1.0 * M, 1.0 * nF)), warm(fixed(940.0 * k, 0.5, 470.0 * pF)) }, 1, false, false, 1.0, -3.9 } } } },
    // ------------------------------------------------------- modern British
    { "Modern British High-Gain",
      { "Gain", nullptr, "Bass", "Middle", "Treble", "Presence", "Resonance", "Master", nullptr },
      { 6.0f, 0.0f, 5.0f, 6.0f, 6.0f, 5.0f, 5.0f, 5.0f, 0.0f }, nullptr,
      { 39.0 * k, 470.0 * pF, 22.0 * nF, 22.0 * nF, 220.0 * k, 1.0 * M, 22.0 * k, 0.0 },
      { 20.0, 60.0, 36.0, 0.25, 0.04, 0.10, 7.0, 1900.0, 90.0, 40.0, 11000.0 }, 5, 1,
      { { { "Crunch", { bright(direct(), 15.0), cold10k(volume(Gain, 1.0 * M, 1.0 * nF)), warm(fixed(940.0 * k, 0.5, 470.0 * pF)) },
            2, false, false, 1.0, -11.0 },
          { "OD1", { bright(direct(), 40.0), unbypassed(volume(Gain, 1.0 * M, 470.0 * pF), 20.0), cold10k(fixed(940.0 * k, 0.4, 100.0 * pF)),
                     warm(fixed(940.0 * k, 0.5, 220.0 * pF)) }, 3, false, false, 1.0, -12.2 },
          { "OD2", { bright(direct(), 40.0), warm(volume(Gain, 1.0 * M, 220.0 * pF), 20.0), cold10k(fixed(940.0 * k, 0.5, 100.0 * pF)),
                     warm(fixed(940.0 * k, 0.5, 100.0 * pF)) }, 3, false, false, 1.0, -12.9 } } } },
    // ------------------------------------------------------ modern American
    { "Modern American High-Gain",
      { "Gain", nullptr, "Bass", "Mid", "Treble", "Presence", nullptr, "Master", nullptr },
      { 6.0f, 0.0f, 4.0f, 5.0f, 6.0f, 5.0f, 5.0f, 5.0f, 0.0f }, nullptr,
      { 47.0 * k, 500.0 * pF, 22.0 * nF, 22.0 * nF, 250.0 * k, 1.0 * M, 25.0 * k, 0.0 },
      { 20.0, 60.0, 45.0, 0.20, 0.06, 0.18, 6.0, 1500.0, 100.0, 35.0, 10000.0 }, 5, 2,
      { { { "Clean", { warm(direct(), 15.0), unbypassed(volume(Gain, 1.0 * M, 120.0 * pF)) }, 1, false, false, 0.7, -5.1 },
          { "Vintage", { warm(direct(), 15.0), warm(volume(Gain, 1.0 * M, 1.0 * nF), 12.0), cold39k(fixed(1.15 * M, 0.41, 0.0)),
                         warm(fixed(800.0 * k, 0.6, 120.0 * pF)) }, 3, false, false, 1.0, -11.2 },
          { "Modern", { warm(direct(), 15.0), warm(volume(Gain, 1.0 * M, 1.0 * nF), 12.0), cold39k(fixed(1.15 * M, 0.41, 120.0 * pF)),
                        warm(fixed(800.0 * k, 0.8, 120.0 * pF)) }, 3, false, false, 1.0, -11.0 } } } },
    // --------------------------------------------------- boutique high-gain
    { "Boutique High-Gain",
      { "Volume", nullptr, "Bass", "Middle", "Treble", "Presence", "Depth", "Master", nullptr },
      { 6.0f, 0.0f, 5.0f, 5.0f, 5.5f, 5.0f, 5.0f, 5.0f, 0.0f }, "Bright",
      { 47.0 * k, 470.0 * pF, 22.0 * nF, 22.0 * nF, 250.0 * k, 1.0 * M, 25.0 * k, 0.0 },
      { 20.0, 60.0, 45.0, 0.20, 0.05, 0.08, 7.0, 2200.0, 85.0, 38.0, 11000.0 }, 5, 1,
      { { { "Clean", { warm(direct(), 12.0), unbypassed(volume(Gain, 1.0 * M, 180.0 * pF, true)) }, 1, false, false, 0.6, -2.6 },
          { "Lead", { warm(direct(), 40.0), warm(volume(Gain, 1.0 * M, 470.0 * pF, true), 30.0), unbypassed(fixed(1.0 * M, 0.2, 0.0), 12.0),
                      cold10k(fixed(940.0 * k, 0.3, 120.0 * pF)), warm(fixed(940.0 * k, 0.5, 120.0 * pF)) }, 4, false, false, 1.0, -12.7 } } } },
} };

} // namespace

const std::array<HeadModel, kNumHeads>& headModels() noexcept { return kHeads; }

} // namespace nightrig::amp

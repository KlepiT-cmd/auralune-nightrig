// Tube heads: stage gains and limits are textbook operating points for the published circuits.
// Solid-state heads: gain structure and clipping are typical values; the tone control ranges are the
// published ones where a manual gives them. docs/dsp/nightrig-bass.md says which is which.
#include "nightrig/bass/BassModels.h"

namespace nightrig::bass {

using namespace amp;
namespace {

constexpr double k = 1e3, M = 1e6, pF = 1e-12, nF = 1e-9;

constexpr Divider direct() { return {}; }
constexpr Divider volume(double cap = 0.0, bool sw = false) { return { Gain, 40.0 * k, 1.0 * M, 1.0, cap, 120.0 * pF, sw }; }
constexpr Divider fixed(double pos) { return { -1, 40.0 * k, 1.0 * M, pos, 0.0, 120.0 * pF, false }; }
constexpr Divider lowOhm() { return { Gain, 1.0 * k, 50.0 * k, 1.0, 0.0, 120.0 * pF, false }; }        // transistor circuits
constexpr Triode warm(Divider d, double hp = 3.0)  { return { d, 58.0, 1.6, 2.0, hp }; }               // 12AX7, bypassed cathode
constexpr Triode lowMu(Divider d, double hp = 3.0) { return { d, 30.0, 2.2, 3.2, hp }; }               // 12AY7
constexpr Triode octal(Divider d, double hp = 3.0) { return { d, 42.0, 1.7, 2.6, hp }; }               // 6SL7
constexpr Triode opamp(Divider d, double gain, double limit, double hp = 5.0) { return { d, gain, limit, limit, hp, 0.0, 0.0, true }; }

constexpr PowerAmp transistor(double rail, double low = 15.0, double high = 14000.0) {
    return { 1.0, 1000.0, rail, 1.0, 0.0, 0.0, 0.0, 2000.0, 90.0, low, high, true };
}

const std::array<HeadModel, kNumHeads> kHeads { {
    // ---------------------------------------------------------------- 1959, 45 W
    { "American Tweed Bass 59",
      { "Vol Bright", "Vol Normal", "Bass", "Middle", "Treble", "Presence", nullptr, nullptr, nullptr },
      { 4.0f, 4.0f, 4.0f, 6.0f, 5.0f, 4.0f, 5.0f, 5.0f, 5.0f }, nullptr,
      { 56.0 * k, 250.0 * pF, 20.0 * nF, 20.0 * nF, 250.0 * k, 1.0 * M, 25.0 * k, 0.0 },
      { 20.0, 55.0, 45.0, 0.35, 0.05, 0.20, 6.0, 1800.0, 90.0, 28.0, 9000.0 }, 0, 0,
      { { { "Jumpered", { lowMu(direct()), warm(volume(100.0 * pF)) }, 1, true, false, 0.22, -4.5 } } } },
    // ---------------------------------------------------------------- 1964, 25 W
    { "American Flip-Top 64",
      { "Volume", nullptr, "Bass", nullptr, "Treble", nullptr, nullptr, nullptr, nullptr },
      { 4.5f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f }, nullptr,
      {},
      { 18.0, 50.0, 38.0, 0.60, 0.02, 0.26, 3.0, 2000.0, 90.0, 28.0, 7500.0 }, 1, 0,
      { { { "Normal", { octal(direct()), octal(volume()) }, 1, false, false, 0.05, -6.5 } } },
      { { { Bass, FilterType::LowShelf, 90.0, 0.6, 11.0, 11.0 }, { Treble, FilterType::HighShelf, 2200.0, 0.6, 18.0, 18.0 } } } },
    // ---------------------------------------------------------------- 1970, 300 W
    { "American Tube Stack 70",
      { "Gain", nullptr, "Bass", "Midrange", "Treble", nullptr, nullptr, "Master", "Mid Freq" },
      { 5.0f, 5.0f, 5.5f, 6.0f, 5.5f, 5.0f, 5.0f, 5.0f, 5.0f }, "Ultra Hi",
      {},
      { 20.0, 70.0, 52.0, 0.25, 0.05, 0.08, 7.0, 2000.0, 90.0, 20.0, 11000.0 }, 2, 0,
      { { { "Normal", { warm(direct()), warm(volume()) }, 1, false, false, 0.30, -3.1 } } },
      { { { Bass, FilterType::LowShelf, 90.0, 0.6, 13.0, 13.0 }, { Mid, FilterType::Bell, 220.0, 0.8, 10.0, 20.0, Cut, 3000.0 },
          { Treble, FilterType::HighShelf, 2200.0, 0.6, 16.0, 24.5 } } },
      { FilterType::HighShelf, 4500.0, 0.6, 10.0 }, "Ultra Lo",
      { { { FilterType::Bell, 500.0, 0.6, -10.0 }, { FilterType::LowShelf, 60.0, 0.7, 3.0 } } }, false },
    // ---------------------------------------------------------------- 1968, 100 W
    { "British Bass 100",
      { "Volume I", "Volume II", "Bass", "Middle", "Treble", "Presence", nullptr, nullptr, nullptr },
      { 5.0f, 4.0f, 5.0f, 6.0f, 5.0f, 4.0f, 5.0f, 5.0f, 5.0f }, nullptr,
      { 56.0 * k, 250.0 * pF, 22.0 * nF, 22.0 * nF, 250.0 * k, 1.0 * M, 25.0 * k, 0.0 },
      { 20.0, 60.0, 36.0, 0.25, 0.05, 0.15, 6.0, 1800.0, 90.0, 28.0, 10000.0 }, 3, 0,
      { { { "Jumpered", { warm(direct()), warm(volume()) }, 1, true, false, 0.20, -11.7 } } } },
    // ---------------------------------------------------------------- 1969, 200 W, transistors
    { "American Solid-State 69",
      { "Volume", nullptr, "Bass", "Vari Effect", "Treble", nullptr, nullptr, nullptr, "Vari Freq" },
      { 5.0f, 5.0f, 5.5f, 6.5f, 5.0f, 5.0f, 5.0f, 5.0f, 6.0f }, "Bright",
      {}, transistor(28.0, 20.0, 9000.0), 4, 0,
      { { { "Normal", { opamp(direct(), 5.0, 6.0), opamp(lowOhm(), 14.0, 1.2) }, 1, false, false, 4.5, -2.5 } } },
      { { { Bass, FilterType::LowShelf, 100.0, 0.6, 14.0, 14.0 }, { Mid, FilterType::Bell, 70.0, 0.9, 14.0, 14.0, Cut, 1100.0 },
          { Treble, FilterType::HighShelf, 2500.0, 0.6, 14.0, 14.0 } } },
      { FilterType::HighShelf, 1800.0, 0.6, 8.0 }, nullptr, {}, false },
    // ---------------------------------------------------------------- 1983, 300 W, transistors
    { "American Solid-State 83",
      { "Volume", nullptr, "Bass", "Lo-Mid", "Treble", "Hi-Mid", nullptr, "Master", nullptr },
      { 5.5f, 5.0f, 5.5f, 5.0f, 5.5f, 6.0f, 5.0f, 5.0f, 5.0f }, "Hi Boost",
      {}, transistor(38.0, 15.0, 15000.0), 5, 0,
      { { { "Normal", { opamp(direct(), 6.0, 5.0), { lowOhm(), 20.0, 1.1, 1.5, 5.0, 0.0, 0.0, true } }, 1, false, false, 36.0, -2.6 } } },
      { { { Bass, FilterType::LowShelf, 90.0, 0.7, 12.0, 12.0 }, { Mid, FilterType::Bell, 250.0, 0.8, 12.0, 12.0 },
          { Presence, FilterType::Bell, 1000.0, 0.8, 12.0, 12.0 }, { Treble, FilterType::HighShelf, 3000.0, 0.7, 12.0, 12.0 } } },
      { FilterType::HighShelf, 3500.0, 0.6, 7.0 }, "Contour",
      { { { FilterType::Bell, 500.0, 0.6, -8.0 }, {} } } },
    // ---------------------------------------------------------------- 1990s, 350 W, tube + transistor
    { "American Hybrid 350",
      { "Gain", "Tube Mix", "Bass", "Lo-Mid", "Treble", "Hi-Mid", nullptr, "Master", nullptr },
      { 5.0f, 5.0f, 6.0f, 4.0f, 6.0f, 5.0f, 5.0f, 5.0f, 5.0f }, "Bright",
      {}, transistor(40.0, 15.0, 16000.0), 6, 0,
      { { { "Normal", { opamp(lowOhm(), 14.0, 1.5), warm(fixed(0.10)) }, 1, false, false, 55.0, 1.3, 0, 1, -5.0 } } },
      { { { Bass, FilterType::LowShelf, 80.0, 0.7, 12.0, 12.0 }, { Mid, FilterType::Bell, 300.0, 0.8, 12.0, 12.0 },
          { Presence, FilterType::Bell, 1500.0, 0.8, 12.0, 12.0 }, { Treble, FilterType::HighShelf, 4000.0, 0.7, 12.0, 12.0 } } },
      { FilterType::HighShelf, 3000.0, 0.6, 7.0 }, "Contour",
      { { { FilterType::Bell, 400.0, 0.5, -8.0 }, { FilterType::LowShelf, 60.0, 0.7, 3.0 } } } },
    // ---------------------------------------------------------------- modern preamp drive
    { "Modern Bass Drive",
      { "Drive", "Blend", "Low", "Lo-Mid", "Treble", "Hi-Mid", nullptr, "Level", nullptr },
      { 6.5f, 7.0f, 5.5f, 5.0f, 5.0f, 5.5f, 5.0f, 5.0f, 5.0f }, "Attack",
      {}, transistor(45.0, 15.0, 12000.0), 7, 0,
      { { { "Growl", { opamp(direct(), 1.0, 9.0), { lowOhm(), 90.0, 0.15, 0.20, 30.0, 220.0, -10.0, true }, { fixed(0.5), 4.0, 0.5, 0.75, 12.0, 0.0, 0.0, true } },
            2, false, false, 45.0, -0.3, 0, 2, 9.0 },
          { "Crush", { opamp(direct(), 1.0, 9.0), { lowOhm(), 240.0, 0.08, 0.08, 60.0, 320.0, -16.0, true }, { fixed(0.6), 5.0, 0.4, 0.4, 12.0, 0.0, 0.0, true } },
            2, false, false, 45.0, -1.2, 0, 2, 9.0 } } },
      { { { Bass, FilterType::LowShelf, 130.0, 0.7, 12.0, 12.0 }, { Mid, FilterType::Bell, 500.0, 0.8, 12.0, 12.0 },
          { Presence, FilterType::Bell, 1500.0, 0.8, 12.0, 12.0 }, { Treble, FilterType::HighShelf, 4000.0, 0.7, 12.0, 12.0 } } },
      { FilterType::HighShelf, 2500.0, 0.6, 9.0, 1 }, "Grunt",
      { { { FilterType::LowShelf, 220.0, 0.6, 9.0, 1 }, {} } } },
} };

const std::array<CabSpec, kNumCabs> kCabs { {
    //  name                          res   Q    thump      body        presence         second           roll  ripple seed  horn
    { "4x10 Open American Tweed",     70, 1.1, 130, 1.0, 420, 0.5, 2300, 3.5, 1.1, 3900, 1.5, 2.2, 4800, 2.4, 101u, -200.0, 3500.0, kWeightFromHz },
    { "1x15 Closed Flip-Top",         55, 1.2,  95, 3.5, 380, 0.0, 1700, 2.0, 1.1, 2700, 0.5, 2.2, 3400, 1.8, 113u, -200.0, 3500.0, kWeightFromHz },
    { "8x10 Sealed",                  58, 1.0, 110, 2.5, 450, -1.0, 2000, 3.0, 1.1, 3300, 2.0, 2.2, 4600, 2.2, 127u, -200.0, 3500.0, kWeightFromHz },
    { "4x12 Closed British Bass",     66, 1.2, 115, 3.5, 480, 0.5, 2100, 3.0, 1.2, 3300, 1.5, 2.2, 4300, 2.4, 131u, -200.0, 3500.0, kWeightFromHz },
    { "1x18 Folded Horn",             45, 1.1,  90, 4.5, 260, 2.5, 1100, 2.0, 1.0, 1900, -1.0, 2.0, 2600, 2.0, 149u, -200.0, 3500.0, kWeightFromHz },
    { "4x10 Ported with Horn",        42, 1.2,  80, 2.5, 450, -2.0, 2200, 2.5, 1.0, 3600, 2.0, 2.0, 5000, 1.6, 157u, -4.0, 3500.0, kWeightFromHz },
    { "4x10 Aluminium Cone",          46, 1.1,  85, 2.0, 500, -4.0, 2800, 3.5, 1.3, 5200, 4.0, 2.0, 7500, 1.4, 163u, -200.0, 3500.0, kWeightFromHz },
    { "2x12 Modern with Tweeter",     40, 1.0,  75, 2.0, 350, -1.0, 2000, 1.5, 0.9, 3800, 1.0, 2.0, 5000, 1.2, 173u, -2.0, 3200.0, kWeightFromHz },
} };

const std::array<pedals::DriveModel, kNumDrives> kDrives { {
    //                      inLow  bass gmin gmax  k+    k-   clean rect g2   k2+   k2-   bell   dB  dark    bright  trim
    { "Warm Preamp",        20e3,  15,  2,   26, 1.60, 2.40, 0.0, 0.0, 0,  0.0,  0.0,   700, -2, 1500, 12000, -12.2, 0.35 },
    { "Round Overdrive",    20e3,  60,  8,   36, 0.75, 0.60, 0.7, 0.0, 0,  0.0,  0.0,   800,  2, 1000,  8000, -14.9, 0.35 },
    { "Grind",              20e3, 180, 18,   50, 1.20, 1.60, 0.0, 0.0, 0,  0.0,  0.0,   900,  3, 1800, 11000, -21.9 },
    { "Wool Fuzz",          12e3,  35, 14,   46, 0.60, 0.60, 0.0, 0.0, 10, 0.55, 0.55,  600, -6,  500,  5000, -10.1 },
    { "Ripped Fuzz",         8e3,  60, 20,   56, 0.25, 0.80, 0.0, 0.0, 14, 0.50, 0.35, 1100,  2, 1200,  9000, -12.1 },
    { "Octave Growl",       10e3,  60, 18,   46, 0.50, 0.50, 0.0, 1.0,  8, 0.45, 0.45,  900,  0, 1200,  8000, -10.6 },
} };

} // namespace

const std::array<HeadModel, kNumHeads>& headModels() noexcept { return kHeads; }
const std::array<CabSpec, kNumCabs>& cabinets() noexcept { return kCabs; }
const std::array<pedals::DriveModel, kNumDrives>& driveModels() noexcept { return kDrives; }

} // namespace nightrig::bass

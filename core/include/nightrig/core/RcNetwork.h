#pragma once
#include <array>
#include <cstddef>

namespace nightrig {

/** Small linear resistor/capacitor network, solved from its netlist and run in
    the time domain. Used for tone stacks and volume controls so that they are
    described by component values and pot positions, not by fitted curves.

    The states are the capacitor voltages (trapezoidal integration), so moving
    a pot while audio runs keeps the stored charge and does not click.
    Fixed-size storage: every method is real-time safe.

    Node 0 is ground, node 1 is the input (ideal voltage source). */
class RcNetwork {
public:
    static constexpr int kMaxNodes = 8, kMaxCaps = 4, kMaxResistors = 12;
    static constexpr int kGround = 0, kInput = 1;

    void clear() noexcept { numRes_ = numCaps_ = 0; maxNode_ = 1; }
    void resistor(int a, int b, double ohms) noexcept;
    void capacitor(int a, int b, double farads) noexcept;

    /** Build the discrete state-space for the current netlist. Keeps the
        capacitor voltages. Returns false (and passes signal) if singular. */
    bool build(int outputNode, double sampleRate) noexcept;
    void reset() noexcept { x_ = {}; uPrev_ = 0.0; }

    inline double process(double u) noexcept {
        const double s = u + uPrev_;
        uPrev_ = u;
        std::array<double, kMaxCaps> n{};
        double y = d_ * u;
        for (int i = 0; i < numCaps_; ++i) {
            double v = bd_[i] * s;
            for (int j = 0; j < numCaps_; ++j) v += ad_[i][j] * x_[static_cast<std::size_t>(j)];
            n[static_cast<std::size_t>(i)] = v;
            y += c_[i] * v;
        }
        x_ = n;
        return y;
    }

private:
    struct Element { int a, b; double value; };
    std::array<Element, kMaxResistors> res_{};
    std::array<Element, kMaxCaps> caps_{};
    int numRes_ = 0, numCaps_ = 0, maxNode_ = 1;
    double ad_[kMaxCaps][kMaxCaps] = {}, bd_[kMaxCaps] = {}, c_[kMaxCaps] = {}, d_ = 1.0;
    std::array<double, kMaxCaps> x_{};
    double uPrev_ = 0.0;
};

} // namespace nightrig
